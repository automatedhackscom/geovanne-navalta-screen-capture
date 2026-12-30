// Separate face-triggered workflow; the existing rectangle/desktop pipelines
// retain their original timing, GPU and annotation logic.
void recordFaceRegion(Job j){
    auto r=std::make_unique<Result>();r->file=j.file;r->log=j.log;
    auto video=j.file;video.replace_extension(L".face-video.tmp.mp4");
    auto part=j.log;part+=L".face-attempt";
    auto encLog=j.log;encLog+=L".face-stream";
    std::vector<fs::path> cuts;
    auto continuousFile=j.file;continuousFile.replace_extension(L".continuous.m4a");
    auto continuousTemp=j.file;continuousTemp.replace_extension(L".continuous.tmp.m4a");
    bool continuousVerified=false;
    std::atomic<int> finalOutputSlots{0};
    std::unique_ptr<geo::WasapiSession> audio;
    std::unique_ptr<geo::region::StreamProcess> process;
    std::unique_ptr<geo::region::StreamQueue> queue;
    std::thread writer;
    std::atomic<bool> writerDone=false,writerError=false;
    std::string writerMessage;
    int encoded=0;
    auto abortWriter=[&]{
        if(queue)queue->abort();
        if(process)process->terminate();
        if(writer.joinable())writer.join();
    };
    struct LogScope{explicit LogScope(const fs::path& p){activeRecordingLog=&p;}~LogScope(){activeRecordingLog=nullptr;}} scope(j.log);
    try{
        if(!j.faceEngine||j.ffprobe.empty())throw std::runtime_error("Face mode needs a selected target and FFprobe.");
        j.firstFrame.clear();j.firstFrame.shrink_to_fit();j.gpu.reset();
        const int fps=j.cfg.fps;
        // Duration policy decouples active video slots, wall-clock cap and continuous audio.
        const auto mode=j.faceContinuity;
        const bool keepAudio=geo::face::continuous(mode),fullVideo=geo::face::fullVideo(mode);
        const auto durationPolicy=geo::tracking::duration(j.tracking,j.cfg.duration,fps,keepAudio);
        const int limit=durationPolicy.activeSlots,wallLimit=durationPolicy.wallSeconds;
        const bool withAudio=geo::nativeAudio(j.audioMode);
        if(keepAudio&&!withAudio)throw std::runtime_error("Continuous audio requires System, Microphone or Both audio.");
        if(j.audioMode==geo::AudioMode::DirectShow)throw std::runtime_error("Choose System, Microphone, Both or None for synchronized face recording.");
        if(fs::space(j.file.parent_path()).available<128ull*1024*1024)throw std::runtime_error("Insufficient free space.");
        std::wstring encoder;
        postPhase(L"Preparing face recording encoder...");
        for(auto& enc:j.streamEncoders){
            if(g.stopped||g.faceFinish)break;
            if(!nativeProbe(j,j.cfg,enc,part,true))continue;
            auto streamCfg=j.cfg;streamCfg.duration=fullVideo?wallLimit:(durationPolicy.wallProgress?wallLimit:j.cfg.duration);
            auto args=geo::region::streamEncodeArgs(streamCfg,enc,video.wstring());
            // Writer submits compact target-only frames or full-clock fallback frames.
            try{process=std::make_unique<geo::region::StreamProcess>(j.ffmpeg,args,encLog);encoder=enc;break;}
            catch(const std::exception& e){logRun(std::string("Face encoder startup failed: ")+e.what());}
        }
        if(!process)throw std::runtime_error("No face-mode encoder started.");
        queue=std::make_unique<geo::region::StreamQueue>(size_t(j.cfg.width)*j.cfg.height*4);
        writer=std::thread([&,mode,fullVideo]{
            try{
                geo::region::StreamFrame frame{};
                if(fullVideo){
                    geo::face::FullFrameComposer composer(mode,size_t(j.cfg.width)*j.cfg.height);
                    auto emit=[&](const std::vector<uint32_t>& pixels){
                        if(g.stopped||queue->aborted())throw std::runtime_error("Face writer canceled.");
                        process->writeFrame(pixels);++encoded;
                    };
                    while(queue->pop(frame)){
                        composer.submit(frame.slot,frame.pixels,emit);
                        queue->recycle(std::move(frame.pixels));
                    }
                    if(!queue->aborted())composer.fillUntil(finalOutputSlots.load(),emit);
                }else while(queue->pop(frame)){
                    if(frame.slot!=encoded)throw std::runtime_error("Non-contiguous compact face frame sequence.");
                    process->writeFrame(frame.pixels);++encoded;queue->recycle(std::move(frame.pixels));
                }
                process->closeInput();
            }catch(const std::exception& e){writerMessage=e.what();writerError=true;queue->abort();}
            writerDone=true;
        });
        geo::face::Timeline timeline;
        geo::tracking::Gate gate;
        geo::tracking::PreBuffer pre(j.tracking.bufferMs,fps,size_t(j.cfg.width)*j.cfg.height*4);
        std::vector<uint32_t> previousScene;
        GeoFaceBox smoothCrop{};
        logRun("Tracking buffer capacity (frames)="+std::to_string(pre.capacity())+"; duration mode="+std::to_string(j.tracking.durationMode));
        postPhase(L"Preparing AI backend (before recording clock)...");
        const auto warm=j.faceEngine->warmup();
        g.trackBackend=warm.selected;g.trackFallback=warm.fallbacks;
        logRun("AI warmup: requested="+std::to_string(j.tracking.backend)+"; selected="+(warm.selected?"OpenCL":"CPU")+"; CPU ms="+std::to_string(warm.cpuMs)+"; OpenCL ms="+std::to_string(warm.openclMs)+"; worst ms="+std::to_string(warm.worstMs)+"; fallback="+std::to_string(warm.fallbacks));
        if(g.stopped||g.faceFinish)throw std::runtime_error("Stopped before recording started.");
        // All source timestamps use a single QPC origin. Audio is temporarily
        // captured on this clock; final WAV uses compact or full timeline.
        int64_t origin=geo::qpc100ns();
        if(withAudio){
            audio=std::make_unique<geo::WasapiSession>(j.file,j.audioMode==geo::AudioMode::System||j.audioMode==geo::AudioMode::Both,
                j.audioMode==geo::AudioMode::Microphone||j.audioMode==geo::AudioMode::Both,wallLimit+2);
            if(keepAudio){audio->start();origin=audio->origin();}
            else{audio->startAsync(origin);audio->waitReady();}
        }
        g.faceClock.store(origin);
        logRun("Face-gated region: full selected rectangle; no mask; fps="+std::to_string(fps)+"; active_limit="+std::to_string(j.cfg.duration)+"; wall_limit="+std::to_string(wallLimit)+"; continuity_mode="+std::to_string(static_cast<int>(mode)));
        postPhase(keepAudio?L"VIDEO PAUSED: searching; AUDIO RECORDING":L"PAUSED: searching for selected face...");
        // Independent producer owns GDI resources on its own thread. No AI,
        // encoder or disk write is allowed to block screen sampling.
        geo::tracking::CaptureQueue samples(size_t(j.cfg.width)*j.cfg.height*4,fps,j.tracking.queueMs);
        std::atomic<int64_t> captureEnd{origin};
        std::string captureError;
        const int capSlots=wallLimit*fps;
        geo::tracking::CaptureThread pump; // joins before captured references are destroyed
        pump.thread=std::thread([&]{
            try{
                geo::region::NativeGrabber grabber;
                int next=0;
                while(!pump.stop&&!g.stopped&&!g.faceFinish&&!writerError){
                    const auto now=geo::qpc100ns();
                    const int desired=geo::tracking::sourceSlot(now-origin,fps,capSlots);
                    if(desired>=capSlots)break;
                    if(desired<next){std::this_thread::sleep_for(1ms);continue;}
                    RECT desktop=virtualScreen();
                    if(j.region.left<desktop.left||j.region.top<desktop.top||j.region.right>desktop.right||j.region.bottom>desktop.bottom)
                        throw std::runtime_error("Display layout changed.");
                    geo::tracking::CaptureSample s;
                    s.pixels=queue->takeBuffer();
                    grabber.grab(j.region,j.cfg.cursor,{},0,s.pixels);
                    s.captured=geo::qpc100ns();
                    s.slot=geo::tracking::sourceSlot(s.captured-origin,fps,capSlots);
                    auto stop=g.faceStopClock.load();
                    if(s.slot>=capSlots||g.stopped||(stop>0&&s.captured>stop)||pump.stop)break;
                    if(s.slot<next)continue;
                    g.trackMissed.fetch_add(s.slot-next);next=s.slot+1;
                    if(samples.push(std::move(s)))++g.trackCaptured;
                }
            }catch(const std::exception& e){captureError=e.what();}
            catch(...){captureError="Unknown capture thread failure.";}
            auto stop=g.faceStopClock.load();
            captureEnd=std::min(origin+int64_t(wallLimit)*10000000,stop>0?stop:geo::qpc100ns());
            samples.finish();
        });
        logRun("Async capture queue slots="+std::to_string(samples.capacity())+"; max frame age ms="+std::to_string(j.tracking.queueMs)+"; rival margin="+std::to_string(j.tracking.margin));
        bool shown=false;int slot=0,missed=0,stale=0,absent=0,lastDiskCheck=-1,lastTrackLog=-1,lastProcessed=-1;
        int64_t acceptedEnd=origin;
        geo::tracking::SceneDebounce debounce;
        geo::tracking::CaptureSample sample;
        bool needsFresh=true;
        while(!g.stopped&&(durationPolicy.wallProgress||timeline.count()<limit)&&samples.pop(sample)){
            if(writerError)throw std::runtime_error("Face encoder failed: "+writerMessage);
            const int actual=sample.slot;
            slot=std::max(slot,actual+1);
            auto now=geo::qpc100ns();
            g.trackAge=int((now-sample.captured)/10000);g.trackQueue=samples.depth();g.trackDropped=samples.dropped()+stale;
            const bool gap=lastProcessed>=0&&actual>lastProcessed+1;
            const bool longGap=lastProcessed>=0&&int64_t(actual-lastProcessed)*1000/fps>std::max(250,j.tracking.interval*2);
            if(gap){pre.clear();needsFresh=true;if(longGap){gate.reset();smoothCrop={};}}
            if(!geo::tracking::freshSample(sample.captured,now,j.tracking.queueMs)){
                ++stale;needsFresh=true;gate.reset();pre.clear();if(shown){shown=false;postPhase(L"VIDEO PAUSED: AI frame expired; searching...");}continue;
            }
            if(actual/(fps*5)!=lastDiskCheck){
                lastDiskCheck=actual/(fps*5);
                if(fs::space(j.file.parent_path()).available<128ull*1024*1024)throw std::runtime_error("Low free disk space.");
            }
            auto frame=std::move(sample.pixels);
            const int64_t sourceMs=(sample.captured-origin)/10000;
            const bool cut=j.tracking.scene&&geo::tracking::sceneDelta(frame,j.cfg.width,j.cfg.height,previousScene)>=42;
            if(cut){gate.reset();pre.clear();smoothCrop={};if(debounce.notify(true,sourceMs,j.tracking.sceneDebounceMs)){++g.trackScene;logRun("Scene change at source slot "+std::to_string(actual));}}
            auto detailed=j.faceEngine->trackTimestamp(frame,j.cfg.width,j.cfg.height,cut||needsFresh,sourceMs);auto track=detailed.base;
            lastProcessed=actual;needsFresh=false;
            now=geo::qpc100ns();
            g.trackMatched=track.matched;g.trackTotal=track.total;g.trackScore=track.similarity;g.trackConfidence=track.confidence;g.trackMs=track.scanMs;g.trackBackend=track.backend;
            g.trackSide=detailed.inferenceSide;g.trackFallback=detailed.fallbacks;g.trackRival=detailed.rival;
            g.trackAge=int((now-sample.captured)/10000);g.trackQueue=samples.depth();g.trackDropped=samples.dropped()+stale;
            if(j.tracking.diagnostics&&actual/fps!=lastTrackLog){lastTrackLog=actual/fps;logRun("Tracking "+std::to_string(track.matched)+"/"+std::to_string(track.total)+"; score="+std::to_string(track.similarity)+"; rival="+std::to_string(detailed.rival)+"; confidence="+std::to_string(track.confidence)+"; ms="+std::to_string(track.scanMs)+"; backend="+(track.backend?"OpenCL":"CPU")+"; side="+std::to_string(detailed.inferenceSide)+"; age="+std::to_string(g.trackAge.load())+"; queue="+std::to_string(g.trackQueue.load())+"; dropped="+std::to_string(g.trackDropped.load())+"; capture_missed="+std::to_string(g.trackMissed.load())+"; fallback="+std::to_string(detailed.fallbacks));}
            if(!geo::tracking::freshSample(sample.captured,now,j.tracking.queueMs)){
                ++stale;needsFresh=true;gate.reset();pre.clear();smoothCrop={};queue->recycle(std::move(frame));if(shown){shown=false;postPhase(L"VIDEO PAUSED: AI frame expired; searching...");}continue;
            }
            const bool verified=track.total>0&&(j.tracking.all?track.matched==track.total:track.matched>0);
            const bool matches=gate.update(verified,sourceMs,j.tracking);
            if(!matches){
                ++absent;if(shown){shown=false;postPhase(keepAudio?L"VIDEO PAUSED: target absent; AUDIO RECORDING":L"PAUSED: target missing or uncertain...");}
                if(pre.capacity())pre.add(actual,std::move(frame));else queue->recycle(std::move(frame));
                // With a pre-buffer, defer fallback slots until the writer receives the next accepted slot or finalizes.
                if(fullVideo&&!pre.capacity()&&!queue->push(actual,{}))++missed;
                continue;
            }
            auto accept=[&](int sourceSlot,std::vector<uint32_t>& pixels,bool wait){
                if(!durationPolicy.wallProgress&&timeline.count()>=limit)return;
                if(wait){auto until=GetTickCount64()+100;while(!queue->hasRoom()&&!g.stopped&&!writerError&&GetTickCount64()<until)std::this_thread::sleep_for(2ms);}
                if(g.stopped||writerError||!queue->push(fullVideo?sourceSlot:timeline.count(),std::move(pixels))){++missed;return;}
                timeline.accept(sourceSlot);
                acceptedEnd=origin+int64_t(sourceSlot+1)*10000000/fps;
                g.faceFrames.store(timeline.count());
            };
            // Optional pre-roll deliberately includes context before confirmation; keep full source timestamps for audio cuts.
            pre.flush(actual,[&](geo::tracking::Sample& sample){accept(sample.slot,sample.pixels,true);});
            if(j.tracking.crop&&track.bounds.w>0){
                auto wanted=geo::tracking::cropBounds(track.bounds,j.cfg.width,j.cfg.height);
                if(!smoothCrop.w)smoothCrop=wanted;
                else{
                    double f=1.0-j.tracking.smoothing/100.0;f=std::max(0.05,f);
                    auto blend=[&](int a,int b){return int(std::lround(a+(b-a)*f));};
                    smoothCrop.w=std::clamp(blend(smoothCrop.w,wanted.w),1,j.cfg.width);smoothCrop.h=std::clamp(blend(smoothCrop.h,wanted.h),1,j.cfg.height);
                    smoothCrop.x=std::clamp(blend(smoothCrop.x,wanted.x),0,j.cfg.width-smoothCrop.w);smoothCrop.y=std::clamp(blend(smoothCrop.y,wanted.y),0,j.cfg.height-smoothCrop.h);
                }
                geo::tracking::cropFrame(frame,j.cfg.width,j.cfg.height,smoothCrop);
            }
            accept(actual,frame,false);
            if(!shown){shown=true;postPhase(keepAudio?L"VIDEO + AUDIO RECORDING: target detected":L"RECORDING: selected target detected",true);}
        }
        pump.join();
        if(!captureError.empty())throw std::runtime_error("Screen capture failed: "+captureError);
        if(writerError)throw std::runtime_error("Face encoder failed: "+writerMessage);
        // Include any trailing source slots not sampled before stop or wall cap.
        const int sourceSlots=geo::face::sessionSlots(captureEnd.load()-origin,fps,capSlots);
        g.trackMissed=std::max(g.trackMissed.load(),sourceSlots-g.trackCaptured.load());
        const int queueDropped=samples.dropped();
        g.trackDropped=queueDropped+stale;
        missed+=g.trackMissed.load()+queueDropped+stale;
        logRun("Async summary: captured="+std::to_string(g.trackCaptured.load())+"; capture_missed="+std::to_string(g.trackMissed.load())+"; queue_overflow="+std::to_string(queueDropped)+"; stale_AI="+std::to_string(stale)+"; unprocessed_at_active_stop="+std::to_string(samples.depth())+"; queue_highwater="+std::to_string(samples.highwater())+"; backend_fallbacks="+std::to_string(g.trackFallback.load()));
        pre.clear();
        if(j.tracking.profile==1&&!g.stopped){try{j.faceEngine->saveProfile(j.trackingProfile);}catch(const std::exception& e){logRun(std::string("Target profile update failed: ")+e.what());}}
        if(g.stopped)throw std::runtime_error("Canceled.");
        if(!keepAudio&&timeline.count()==0)throw std::runtime_error("No verified target frames were recorded. Nothing saved.");
        int totalSlots=timeline.count();
        if(keepAudio){
            // Stop timestamp is captured in UI, not after a slow inference.
            auto stop=g.faceStopClock.load();
            auto end=captureEnd.load();
            if(stop>0)end=std::min(end,stop);
            if(!durationPolicy.wallProgress&&timeline.count()>=limit)end=std::min(end,acceptedEnd);
            totalSlots=std::max(timeline.spans().empty()?0:timeline.spans().back().end,
                geo::face::sessionSlots(end-origin,fps,wallLimit*fps));
            if(durationPolicy.wallProgress||timeline.count()<limit)totalSlots=std::max(slot,totalSlots);
            totalSlots=std::clamp(totalSlots,0,wallLimit*fps);
            if(!totalSlots)throw std::runtime_error("No continuous audio recorded.");
            acceptedEnd=origin+int64_t(totalSlots)*10000000/fps;
        }
        while(audio&&geo::qpc100ns()<acceptedEnd&&!g.stopped)std::this_thread::sleep_for(2ms);
        if(audio){
            audio->finish();
            if(keepAudio)for(size_t i=0;i<audio->packets().size();++i)
                logRun("Continuous audio endpoint "+std::to_string(i)+" captured packet frames="+std::to_string(audio->packets()[i]));
        }
        finalOutputSlots.store(fullVideo?totalSlots:timeline.count());
        queue->finish();postPhase(keepAudio?L"Synchronizing continuous audio and video...":L"Compiling target-only video...",false,true);
        auto makeCuts=[&](const geo::face::Timeline& selected,const wchar_t* suffix){
            std::vector<std::wstring> paths;
            for(auto& wav:audio->files()){
                auto cut=wav;cut+=suffix;cuts.push_back(cut);
                geo::face::cutWave(wav,cut,selected,fps);
                paths.push_back(cut.wstring());
            }
            return paths;
        };
        // In separate mode, validate/publish independent audio first. A zero-face
        // session still has a useful audio file even if no MP4 can be produced.
        if(geo::face::separateAudio(mode)){
            auto paths=makeCuts(geo::face::fullTimeline(totalSlots),L".continuous.wav");
            auto args=geo::face::audioOnlyArgs(paths,totalSlots,fps,j.cfg.audioKbps,continuousTemp.wstring());
            if(run(j.ffmpeg,args,part,120+wallLimit)!=0||g.stopped)throw std::runtime_error("Continuous audio export failed.");
            appendLog(j.log,part,L"Continuous M4A encode");
            if(run(j.ffprobe,{L"-v",L"error",L"-show_entries",L"stream=codec_name,codec_type,duration:format=duration",L"-of",L"compact=p=1:nk=0",continuousTemp.wstring()},part,30)!=0)
                throw std::runtime_error("Continuous audio probe failed.");
            std::ifstream ai(part,std::ios::binary);std::string metadata((std::istreambuf_iterator<char>(ai)),{});ai.close();
            appendLog(j.log,part,L"Continuous M4A verification");
            if(!geo::face::validAudioOnly(geo::parseFfprobeCompact(metadata),double(totalSlots)/fps)
                ||run(j.ffmpeg,{L"-v",L"error",L"-xerror",L"-i",continuousTemp.wstring(),L"-map",L"0:a:0",L"-f",L"null",L"-"},part,120+wallLimit)!=0||g.stopped)
                throw std::runtime_error("Continuous audio timing or decode verification failed.");
            if(!MoveFileExW(continuousTemp.c_str(),continuousFile.c_str(),MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Cannot publish continuous audio file.");
            continuousVerified=true;r->audioFile=continuousFile;
            if(!fullVideo&&timeline.count()==0)throw std::runtime_error("No verified target frames; continuous audio saved.");
        }
        auto deadline=GetTickCount64()+uint64_t(keepAudio?std::max(60,wallLimit*3+60):60)*1000;
        while(!writerDone){
            if(g.stopped||GetTickCount64()>=deadline)throw std::runtime_error("Face encoder finalization canceled or timed out.");
            std::this_thread::sleep_for(20ms);
        }
        writer.join();
        if(writerError||encoded!=(fullVideo?totalSlots:timeline.count()))throw std::runtime_error("Face frame accounting mismatch.");
        while(process->wait(100)!=WAIT_OBJECT_0){
            if(g.stopped||GetTickCount64()>=deadline)throw std::runtime_error("Face MP4 finalization timed out.");
        }
        if(process->code()!=0)throw std::runtime_error("FFmpeg face encoding failed.");
        appendLog(j.log,encLog,L"Face stream encoder");
        double duration=double(encoded)/fps;
        logRun("Output frames="+std::to_string(encoded)+"; verified target frames="+std::to_string(timeline.count())+"; continuous source slots="+std::to_string(totalSlots)+"; excluded no-target samples="+std::to_string(absent)+"; missed slots="+std::to_string(missed)+"; intervals="+std::to_string(timeline.spans().size()));
        if(withAudio){
            auto paths=makeCuts(fullVideo?geo::face::fullTimeline(totalSlots):timeline,L".compact.wav");
            postPhase(fullVideo?L"Synchronizing full-session audio...":L"Synchronizing only accepted audio intervals...",false,true);
            auto args=geo::face::muxArgs(video.wstring(),paths,encoded,fps,j.cfg.audioKbps,j.file.wstring());
            if(run(j.ffmpeg,args,part,120+wallLimit)!=0)throw std::runtime_error("Face audio compilation failed.");
            appendLog(j.log,part,fullVideo?L"Full-session face audio mux":L"Compact face audio mux");
        }else fs::rename(video,j.file);
        if(g.stopped)throw std::runtime_error("Canceled.");
        if(run(j.ffprobe,{L"-v",L"error",L"-show_entries",L"stream=codec_name,codec_type,width,height,avg_frame_rate,pix_fmt,nb_frames,duration:format=duration",L"-of",L"compact=p=1:nk=0",j.file.wstring()},part,30)!=0)
            throw std::runtime_error("Face MP4 probe failed.");
        std::ifstream in(part,std::ios::binary);std::string content((std::istreambuf_iterator<char>(in)),{});in.close();
        appendLog(j.log,part,L"Face MP4 verification");
        auto p=geo::parseFfprobeCompact(content);auto [w,h]=geo::targetSize(j.cfg);
        if(p.nbFrames!=encoded||!geo::quality::validOutput(p,duration,withAudio,"h264",w,h,fps,j.cfg.chroma444)||
            (fullVideo&&!geo::face::fullAudioVideoTiming(p,duration)))
            throw std::runtime_error("Face MP4 timing, audio or frame validation failed.");
        std::vector<std::wstring> decode={L"-v",L"error",L"-xerror",L"-i",j.file.wstring(),L"-map",L"0:v:0"};
        if(withAudio)decode.insert(decode.end(),{L"-map",L"0:a:0"});
        decode.insert(decode.end(),{L"-f",L"null",L"-"});
        if(run(j.ffmpeg,decode,part,120+wallLimit)!=0||g.stopped)throw std::runtime_error("Face MP4 decode verification failed or canceled.");
        r->success=true;r->encoder=encoder;
        r->message=fullVideo?L"Video and continuous audio saved. Missing-face frames replaced.":
            (continuousVerified?L"Target MP4 and continuous M4A audio saved.":L"Target video saved. Unselected intervals removed (except enabled pre-buffer).");
        if(missed)r->recordingNote=fullVideo?L"Some video sampling slots used fallback frames; audio timeline preserved. See log.":
            L"Some sampling slots were skipped due to processing speed; see log.";
        if(geo::quality::enabled(j.quality)&&!g.stopped){j.faceEncodedFrames=encoded;j.cfg.duration=std::max(1,(encoded+fps-1)/fps);enhanceVerifiedSource(j,*r,part,hasNvencRuntime(),{});}
    }catch(const std::exception& e){logRun(std::string("Face mode error: ")+e.what());r->message=widen(e.what());}
    abortWriter();audio.reset();g.faceClock.store(0);
    if(!r->success){appendLog(j.log,encLog,L"Face encoder diagnostics on failure");appendLog(j.log,part,L"Last face processing diagnostics");}
    std::error_code ec;for(auto& p:cuts)fs::remove(p,ec);
    fs::remove(continuousTemp,ec);
    if(!r->success&&continuousVerified&&!g.stopped){
        // Keep validated M4A even if the compact video was empty or failed.
        fs::remove(j.file,ec);r->success=true;r->audioOnly=true;r->file=continuousFile;r->encoder=L"AAC";
        r->message=L"Continuous audio saved; no verified MP4. See diagnostic log.";
    }
    if(!r->success&&continuousVerified&&g.stopped){fs::remove(continuousFile,ec);r->audioFile.clear();}
    fs::remove(part,ec);fs::remove(encLog,ec);
    if(r->success||g.stopped)fs::remove(video,ec);
    else if(existsFile(video)&&fs::file_size(video,ec)>256)r->message+=L" Video-only recovery: "+video.filename().wstring();
    else fs::remove(video,ec);
    if(!r->success){fs::remove(j.file,ec);if(g.stopped){r->canceled=true;r->message=L"Face session canceled.";}else if(g.faceFinish&&g.faceFrames==0&&!geo::face::continuous(j.faceContinuity)){r->canceled=true;r->message=L"No target frames captured.";}}
    if(PostMessageW(g.win,WM_DONE,0,reinterpret_cast<LPARAM>(r.get())))r.release();
}
