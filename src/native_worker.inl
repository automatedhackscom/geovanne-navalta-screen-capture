// Included in main.cpp after the established logging, process, validation and
// enhancement helpers. Custom-region acquisition does not use gdigrab.
// Prepare only synthetic frames before selection. Probe all applicable candidates
// and retain the first successful one plus available fallbacks.
// Session cache only; keep failures retryable and separate from legacy probes.
bool nativeProbe(Job& j,const geo::CaptureConfig& c,const std::wstring& enc,const fs::path& part,bool live,std::atomic<bool>* stop=nullptr){
    auto key=L"native-stream|"+geo::command(geo::region::streamProbeArgs(c,enc));
    {std::lock_guard<std::mutex> lock(g.encoderCacheMutex);
        if(g.encoderCacheFfmpeg!=j.ffmpeg.wstring()){g.encoderCacheFfmpeg=j.ffmpeg.wstring();g.encoderProbeCache.clear();}
        if(g.encoderProbeCache.count(key)&&g.encoderProbeCache.at(key)){std::ofstream out(part,std::ios::trunc);out<<"Successful session probe cache hit; no new encoder probe executed.\n";return true;}
    }
    bool ok=run(j.ffmpeg,geo::region::streamProbeArgs(c,enc),part,12,live,nullptr,0,stop)==0;
    if(ok){std::lock_guard<std::mutex> lock(g.encoderCacheMutex);g.encoderProbeCache[key]=true;}
    return ok;
}
void armStreaming(Job& j){
    auto part=j.log;part+=L".arm";
    geo::CaptureConfig probe=j.cfg;
    probe.width=std::min(1280,geo::region::evenPad(probe.width));probe.height=std::min(720,geo::region::evenPad(probe.height));
    auto candidates=j.cfg.chroma444?std::vector<std::wstring>{L"libx264"}:geo::encoderCandidates(j.encoder,hasNvencRuntime());
    if(j.encoder==0){
        HMODULE amf=LoadLibraryExW(L"amfrt64.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(amf)FreeLibrary(amf);
        else candidates.erase(std::remove(candidates.begin(),candidates.end(),L"h264_amf"),candidates.end());
    }
    for(const auto& enc:candidates){
        auto code=nativeProbe(j,probe,enc,part,false)?0:1;
        appendLog(j.log,part,L"Pre-selection synthetic encoder check "+enc);
        if(code==0)j.streamEncoders.push_back(enc);
    }
    std::error_code ec;fs::remove(part,ec);
    if(j.streamEncoders.empty())throw std::runtime_error("No selected H.264 encoder passed startup checks. See diagnostic log.");
    // DXGI pointer color/monochrome/masked-color metadata is handled before masking.
    if((j.encoder==0||j.encoder==3)&&!j.cfg.chroma444){
        try{j.gpu=std::make_unique<geo::region::GpuRegion>();}
        catch(const std::exception& e){std::ofstream out(j.log,std::ios::app);out<<"GPU pre-arm unavailable: "<<e.what()<<"\n";}
    }
}
// At most one speculative synthetic probe per open selector. No real desktop
// frames are captured. The confirmed-size probe is still required unless the
// exact same encoder argument key was already validated.
void prefetchBrushProbe(Job& j,geo::region::Rect rect){
    if(!rect.isValid()||j.streamEncoders.empty())return;
    auto cfg=j.cfg;cfg.width=geo::region::evenPad(rect.width());cfg.height=geo::region::evenPad(rect.height());
    auto enc=j.streamEncoders.front();
    auto key=L"native-stream|"+geo::command(geo::region::streamProbeArgs(cfg,enc));
    {
        std::lock_guard<std::mutex> lk(g.encoderCacheMutex);
        if(g.encoderCacheFfmpeg==j.ffmpeg.wstring()&&g.encoderProbeCache.count(key)&&g.encoderProbeCache.at(key))return;
    }
    if(j.brushProbe){
        if(j.brushProbe->key==key||!j.brushProbe->done.load())return;
        if(j.brushProbe->worker.joinable())j.brushProbe->worker.join();
        appendLog(j.log,j.brushProbe->log,L"Completed speculative brush encoder check");
        j.brushProbe.reset();
    }
    auto pre=std::make_unique<BrushProbe>();pre->key=key;pre->log=j.log;pre->log+=L".brush-probe";
    auto* state=pre.get();auto exe=j.ffmpeg;
    state->worker=std::thread([state,exe,cfg,enc]{
        try{
            const auto started=GetTickCount64();
            Job probeJob;probeJob.ffmpeg=exe;
            state->ok=nativeProbe(probeJob,cfg,enc,state->log,false,&state->stop);
            std::ofstream log(state->log,std::ios::app);
            log<<"Speculative probe during brush editing: "<<toUtf8(enc)<<" "<<cfg.width<<"x"<<cfg.height
                <<"; accepted="<<state->ok<<"; elapsed_ms="<<(GetTickCount64()-started)<<"\n";
        }catch(const std::exception& e){try{std::ofstream out(state->log,std::ios::app);out<<"Speculative probe failed: "<<e.what()<<"\n";}catch(...){}}
        state->done=true;
    });
    j.brushProbe=std::move(pre);
}
void writeSelectionMask(const fs::path& file,const geo::region::Rect& r,const std::vector<uint8_t>& mask){
    const int w=geo::region::evenPad(r.width()),h=geo::region::evenPad(r.height());
    std::ofstream out(file,std::ios::binary|std::ios::trunc);out<<"P5\n"<<w<<" "<<h<<"\n255\n";
    std::vector<uint8_t> line(w,0);
    for(int y=0;y<h;++y){std::fill(line.begin(),line.end(),0);if(y<r.height())for(int x=0;x<r.width();++x)
        line[x]=mask.empty()?255:mask[size_t(y)*r.width()+x];
        out.write(reinterpret_cast<const char*>(line.data()),line.size());
    }
    if(!out)throw std::runtime_error("Cannot save immutable alpha mask.");
}
void recordNativeRegion(Job j){
    auto r=std::make_unique<Result>();r->file=j.file;r->log=j.log;
    auto alphaMask=j.file;alphaMask+=L".selection.pgm";
    auto partial=j.log;partial+=L".attempt";
    auto telemetryPart=j.log;telemetryPart+=L".gpu-counters";
    auto videoOnly=j.file;videoOnly.replace_extension(L".video-only.mp4");
    auto dshowFile=j.file;dshowFile+=L".dshow.wav";
    auto dshowLog=j.log;dshowLog+=L".dshow";
    auto webm=j.file;webm.replace_extension(L".webm");
    auto webmTemp=j.file;webmTemp.replace_extension(L".webm.tmp");
    bool keepVideo=false;
    struct LogScope{explicit LogScope(const fs::path& p){activeRecordingLog=&p;}~LogScope(){activeRecordingLog=nullptr;}} scope(j.log);
    std::atomic<bool> stopAudio{false};
    std::thread directShow;
    int64_t directLaunch=0;DWORD directCode=2;std::string directError;
    std::unique_ptr<geo::WasapiSession> audio;
    auto joinDirect=[&](bool abort){
        if(abort)stopAudio=true;
        if(directShow.joinable())directShow.join();
    };
    std::unique_ptr<geo::region::GpuTelemetry> telemetry;
    try{
        const auto& rect=j.region;
        const int pw=j.cfg.width,ph=j.cfg.height,fps=j.cfg.fps,total=j.cfg.duration*fps;
        if(j.firstFrame.size()!=size_t(pw)*ph||!j.firstClock)throw std::runtime_error("Missing first native frame.");
        logRun("Native region: "+std::to_string(rect.left)+","+std::to_string(rect.top)+" -> "+std::to_string(rect.right)+","+std::to_string(rect.bottom));
        logRun("First frame after confirmation (ms): "+std::to_string(j.firstTick-j.releaseTick)+"; padded canvas "+std::to_string(pw)+"x"+std::to_string(ph));
        logRun(std::string("Selection mode: ")+(j.brushMask.empty()?(j.path.empty()?"Rectangle":"Legacy path"):"Smart Brush")+"; raw_frame_disk_buffer_bytes=0");
        if(!j.brushMask.empty())logRun("Brush selected pixels="+std::to_string(std::count(j.brushMask.begin(),j.brushMask.end(),uint8_t(255)))+"; bounding pixels="+std::to_string(j.brushMask.size()));
        // Start audio independently; WASAPI uses the video QPC origin and pads only
        // the missing initial samples. No endpoint initialization blocks live frames.
        if(geo::nativeAudio(j.audioMode)){
            audio=std::make_unique<geo::WasapiSession>(j.file,j.audioMode==geo::AudioMode::System||j.audioMode==geo::AudioMode::Both,
                j.audioMode==geo::AudioMode::Microphone||j.audioMode==geo::AudioMode::Both,j.cfg.duration+2);
            audio->startAsync(j.firstClock);
        }else if(j.audioMode==geo::AudioMode::DirectShow){
            directShow=std::thread([&]{
                try{
                    directCode=run(j.ffmpeg,{L"-hide_banner",L"-loglevel",L"warning",L"-y",L"-f",L"dshow",L"-i",L"audio="+j.cfg.audio,
                        L"-t",std::to_wstring(j.cfg.duration),L"-vn",L"-c:a",L"pcm_s16le",L"-ar",L"48000",L"-ac",L"2",dshowFile.wstring()},
                        dshowLog,j.cfg.duration+30,true,&directLaunch,0,&stopAudio);
                }catch(const std::exception& e){directError=e.what();}
            });
        }
        // Only compressed MP4, optional PCM audio, a single alpha mask, and
        // diagnostic logs are written. No duration-proportional BGRA disk spool.
        if(fs::space(j.file.parent_path()).available<16ull*1024*1024)
            throw std::runtime_error("Not enough free disk space for compressed video output.");
        postPhase(j.brushMask.empty()&&j.path.empty()?L"Recording exact rectangle...":L"Recording exact brush selection...",true,false,j.firstTick);
        telemetry=std::make_unique<geo::region::GpuTelemetry>(telemetryPart);
        std::vector<uint8_t> mask=std::move(j.brushMask);
        if(mask.empty()&&!j.path.empty())mask=geo::region::buildMask(j.path,rect);
        if(!mask.empty()&&mask.size()!=size_t(rect.width())*rect.height())throw std::runtime_error("Brush mask dimensions mismatch.");
        if(!mask.empty())for(int y=0;y<rect.height();++y)for(int x=0;x<rect.width();++x){
            auto k=size_t(y)*pw+x;j.firstFrame[k]=geo::region::maskedPixel(j.firstFrame[k],mask[size_t(y)*rect.width()+x],j.background);
        }
        if(j.gpu){
            try{j.gpu->configure(rect,mask,j.background,j.firstPresent,j.cfg.cursor);j.gpu->bootstrap(j.firstFrame);}
            catch(const std::exception& e){logRun(std::string("GPU region setup failed; CPU capture fallback: ")+e.what());j.gpu.reset();}
        }
        const bool needAudio=geo::wantsAudio(j.audioMode);
        auto dest=needAudio?videoOnly:j.file;
        std::wstring usedEncoder;
        geo::region::FrameScheduleStats stats;
        int64_t captureCpuStart=0;
        auto cpuTime=[](){FILETIME ct{},et{},kt{},ut{};if(!GetProcessTimes(GetCurrentProcess(),&ct,&et,&kt,&ut))return int64_t(0);
            auto ticks=[](FILETIME t){return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;};
            return int64_t(ticks(kt)+ticks(ut));};
        captureCpuStart=cpuTime();
        auto checkDisplay=[&]{
            if(g.stopped.load())throw std::runtime_error("Canceled.");
            RECT display=virtualScreen();
            if(rect.left<display.left||rect.top<display.top||rect.right>display.right||rect.bottom>display.bottom)
                throw std::runtime_error("Display layout changed during region recording.");
        };
        // High-resolution waitable timer when supported (Windows 10 1803+).
        // Bound every wait for cancellation; only the final sub-ms uses yield.
        struct SlotTimer{
            HANDLE h=CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_MODIFY_STATE|SYNCHRONIZE);
            bool highRes=h!=nullptr;
            SlotTimer(){if(!h)h=CreateWaitableTimerW(nullptr,FALSE,nullptr);}
            ~SlotTimer(){if(h)CloseHandle(h);}
        } slotTimer;
        logRun(std::string("Frame scheduler: QPC + ")+(slotTimer.highRes?"high-resolution waitable timer":slotTimer.h?"standard waitable timer":"sleep fallback"));
        auto waitSlot=[&](int slot){
            const auto due=j.firstClock+int64_t(slot)*10000000/fps;
            checkDisplay();
            for(;;){
                if(g.stopped.load())throw std::runtime_error("Canceled.");
                auto now=geo::qpc100ns();if(now>=due)break;
                const auto remaining=due-now;
                if(remaining>10000){
                    LARGE_INTEGER delay{};delay.QuadPart=-std::min<int64_t>(remaining-5000,200000);
                    if(slotTimer.h&&SetWaitableTimer(slotTimer.h,&delay,0,nullptr,nullptr,FALSE))
                        WaitForSingleObject(slotTimer.h,30);
                    else std::this_thread::sleep_for(std::chrono::microseconds(std::max<int64_t>(100,( -delay.QuadPart)/10)));
                }else SwitchToThread();
            }
        };
        // Native, GPU-only surface submission is only attempted for original
        // bitrate quality (not CRF/444) and a single Intel
        // output. It must identify an actual hardware/ D3D11-aware MFT.
        bool nativeMF=false;
        if(j.gpu&&j.cfg.qualityCrf<0&&!j.cfg.chroma444&&(j.encoder==0||j.encoder==3)){
            std::unique_ptr<geo::region::MfSurfaceWriter> mf;
            try{
                mf=std::make_unique<geo::region::MfSurfaceWriter>(*j.gpu,j.cfg,dest);
                mf->write(0);
                nativeMF=true;usedEncoder=L"Intel D3D11 / Media Foundation H.264";
                logRun("Pipeline: native D3D11 masked GPU surface -> NV12 video processor -> hardware MFT (bootstrap CPU frame uploaded once).");
            }catch(const std::exception& e){
                mf.reset();logRun(std::string("Native MF startup rejected; streaming QSV fallback: ")+e.what());
                std::error_code ec;fs::remove(dest,ec);
            }
            if(nativeMF){
                if(j.brushProbe)j.brushProbe->stop=true;
                bool nativeCaptureFallback=false;
                geo::region::NativeGrabber fallbackGrabber;
                for(int i=1;i<total;){
                    waitSlot(i);auto now=geo::qpc100ns();
                    int reached=geo::region::reachedSlot(now-j.firstClock,fps,total);
                    if(now>=j.firstClock+int64_t(j.cfg.duration)*10000000){
                        mf->write(i++);++stats.deadline;continue;
                    }
                    if(i<reached){mf->write(i++);++stats.scheduler;continue;}
                    bool updated=false;
                    if(geo::qpc100ns()<j.firstClock+int64_t(j.cfg.duration)*10000000){
                        if(!nativeCaptureFallback){
                            try{updated=j.gpu->acquire();}
                            catch(const std::exception& e){logRun(std::string("DXGI lost during GPU recording; CPU masked upload fallback: ")+e.what());nativeCaptureFallback=true;}
                        }
                        if(nativeCaptureFallback){std::vector<uint32_t> f;fallbackGrabber.grab(rect,j.cfg.cursor,mask,j.background,f);j.gpu->bootstrap(f);updated=true;}
                    }
                    if(updated)++stats.fresh;
                    else if(geo::qpc100ns()>=j.firstClock+int64_t(j.cfg.duration)*10000000)++stats.deadline;
                    else ++stats.idle;
                    mf->write(i++);
                }
                waitSlot(total);
                postPhase(L"Finalizing GPU surface MP4...",false,true);
                mf->finish();mf.reset();
            }
        }
        if(!nativeMF){
            // Selected encoder already passed a synthetic check before the overlay
            // appeared. Do not re-capture a failed midstream recording from the
            // future; report failure if a live encoder dies after commitment.
            if(j.streamEncoders.empty())throw std::runtime_error("No working streaming H.264 encoder.");
            std::unique_ptr<geo::region::StreamProcess> process;
            std::mutex processMutex;
            auto probePart=j.log;probePart+=L".stream";
            auto exactPart=j.log;exactPart+=L".actual-probe";
            geo::region::StreamQueue queue(size_t(pw)*ph*4);
            logRun("Raw queue capacity frames="+std::to_string(queue.capacity())+"; bytes="+std::to_string(queue.capacity()*size_t(pw)*ph*4));
            if(!queue.push(0,std::move(j.firstFrame)))throw std::runtime_error("Cannot queue the first frame.");
            std::atomic<bool> writerDone=false,writerFailed=false,stopEncoder=false;std::string writerError;int encoded=0;
            std::thread writer([&]{
                activeRecordingLog=&j.log;
                try{
                    // The immediate first frame is already queued. Run probes
                    // concurrently with live acquisition, not before the first
                    // snapshot. A QSV rejection picks the next working encoder.
                    for(const auto& enc:j.streamEncoders){
                        if(stopEncoder||g.stopped)throw std::runtime_error("Canceled.");
                        auto args=geo::region::streamEncodeArgs(j.cfg,enc,dest.wstring());
                        bool passed=false;
                        auto key=L"native-stream|"+geo::command(geo::region::streamProbeArgs(j.cfg,enc));
                        if(j.brushProbe&&j.brushProbe->key==key){
                            if(j.brushProbe->worker.joinable())j.brushProbe->worker.join();
                            passed=j.brushProbe->ok;
                            appendLog(j.log,j.brushProbe->log,L"Exact brush selection speculative encoder check "+enc);
                            logRun(std::string("Reused exact brush probe: ")+(passed?"accepted":"rejected; retrying exact confirmation probe"));
                        }else if(j.brushProbe)j.brushProbe->stop=true;
                        if(!passed){
                            passed=nativeProbe(j,j.cfg,enc,exactPart,true,&stopEncoder);
                            appendLog(j.log,exactPart,(passed?L"Selected-dimensions encoder accepted ":L"Selected-dimensions encoder rejected ")+enc);
                        }
                        if(!passed)continue;
                        try{
                            std::lock_guard<std::mutex> lk(processMutex);
                            if(stopEncoder)throw std::runtime_error("Canceled.");
                            process=std::make_unique<geo::region::StreamProcess>(j.ffmpeg,args,probePart);
                            telemetry->setEncoderPid(process->pid());usedEncoder=enc;logRun("Streaming command: "+toUtf8(geo::command(args)));break;
                        }catch(const std::exception& e){logRun(std::string("Streaming startup failed: ")+e.what());}
                    }
                    if(!process)throw std::runtime_error("All live encoder startup checks failed.");
                    geo::region::StreamFrame frame{};std::vector<uint32_t> previous;
                    while(queue.pop(frame)){
                        if(frame.slot<encoded)continue;
                        if(encoded==0&&frame.slot!=0)throw std::runtime_error("First frame is missing.");
                        while(encoded<frame.slot){if(previous.empty())throw std::runtime_error("Invalid frame timeline.");process->writeFrame(previous);++encoded;}
                        queue.recycle(std::move(previous));
                        previous=std::move(frame.pixels);process->writeFrame(previous);++encoded;
                    }
                    if(!queue.aborted())while(encoded<total){if(previous.empty())throw std::runtime_error("Invalid frame timeline.");process->writeFrame(previous);++encoded;}
                    process->closeInput();
                }catch(const std::exception& e){writerError=e.what();writerFailed=true;queue.abort();if(process)process->closeInput();}
                writerDone=true;activeRecordingLog=nullptr;
            });
            auto stopWriter=[&]{
                stopEncoder=true;if(j.brushProbe)j.brushProbe->stop=true;queue.abort();
                {std::lock_guard<std::mutex> lk(processMutex);if(process)process->terminate();}
                if(writer.joinable())writer.join();
            };
            try{
                geo::region::NativeGrabber grabber;
                for(int i=1;i<total;){
                    waitSlot(i);
                    if(writerFailed.load())throw std::runtime_error("Streaming encoder failed during live capture; see encoder log.");
                    if(i%fps==0){std::lock_guard<std::mutex> lk(processMutex);if(process)logRun(process->metrics());}
                    int reached=geo::region::reachedSlot(geo::qpc100ns()-j.firstClock,fps,total);
                    i=stats.advance(i,reached);
                    if(geo::qpc100ns()>=j.firstClock+int64_t(j.cfg.duration)*10000000){stats.deadline+=total-i;break;}
                    // Don't issue GPU copies, synchronous Map/readback or GDI
                    // capture for a frame that cannot be accepted. DXGI returns
                    // the latest available desktop on the next eligible slot.
                    if(!queue.hasRoom()){++stats.backpressure;++i;continue;}
                    std::vector<uint32_t> next;
                    bool fresh=true;
                    if(j.gpu){
                        try{fresh=j.gpu->acquire();if(fresh){next=queue.takeBuffer();j.gpu->read(next);}}
                        catch(const std::exception& e){logRun(std::string("GPU acquisition failed; switching to exact GDI mask: ")+e.what());j.gpu.reset();fresh=true;if(next.empty())next=queue.takeBuffer();grabber.grab(rect,j.cfg.cursor,mask,j.background,next);}
                    }else{next=queue.takeBuffer();grabber.grab(rect,j.cfg.cursor,mask,j.background,next);}
                    if(fresh){if(queue.push(i,std::move(next)))++stats.fresh;else ++stats.backpressure;}
                    else ++stats.idle;
                    ++i;
                }
                waitSlot(total);
                queue.finish();
                postPhase(L"Finishing live MP4 encoder...",false,true);
                const auto deadline=GetTickCount64()+60000;
                while(!writerDone.load()){
                    if(g.stopped.load()||GetTickCount64()>=deadline)throw std::runtime_error("Streaming encoder finalization timed out or canceled.");
                    std::this_thread::sleep_for(20ms);
                }
                writer.join();
                if(writerFailed.load()||!process||encoded!=total)throw std::runtime_error("Streaming frame count failed: "+writerError);
                while(process->wait(100)!=WAIT_OBJECT_0){
                    if(g.stopped.load()||GetTickCount64()>=deadline)throw std::runtime_error("Streaming MP4 finalization timed out or canceled.");
                }
                logRun("Streaming exit="+std::to_string(process->code())+"; input_frames="+std::to_string(encoded)+"; queue_high_water="+std::to_string(queue.highWater())+"; queue_rejected="+std::to_string(queue.dropped()));
                appendLog(j.log,probePart,L"Live streaming encoder output");
                if(process->code()!=0)throw std::runtime_error("Streaming encoder returned a nonzero exit.");
            }catch(...){
                stopWriter();appendLog(j.log,probePart,L"Aborted streaming encoder");std::error_code ec;fs::remove(probePart,ec);fs::remove(exactPart,ec);throw;
            }
            std::error_code ec;fs::remove(probePart,ec);fs::remove(exactPart,ec);
            logRun(std::string("Pipeline used: ")+(j.gpu?"D3D11 GPU crop/mask with CPU readback":"GDI exact CPU mask")+" -> "+toUtf8(usedEncoder)+" -> MP4");
        }
        if(telemetry){telemetry->finish();appendLog(j.log,telemetryPart,L"Per-process GPU engine samples (optional, engine-type sums)");telemetry.reset();}
        if(j.brushProbe){
            j.brushProbe->stop=true;if(j.brushProbe->worker.joinable()){
                j.brushProbe->worker.join();appendLog(j.log,j.brushProbe->log,L"Unused speculative brush probe");
            }
            j.brushProbe.reset();
        }
        if(stats.accounted()!=total)throw std::runtime_error("Frame scheduler accounting mismatch.");
        logRun("Frame acquisition complete: live="+std::to_string(stats.fresh)+" repeated="+std::to_string(stats.repeated())+
            "; idle_no_new_dxgi_frame="+std::to_string(stats.idle)+"; backpressure_skipped="+std::to_string(stats.backpressure)+
            "; scheduler_missed="+std::to_string(stats.scheduler)+"; deadline_skipped="+std::to_string(stats.deadline)+
            "; capture_process_cpu_ms="+std::to_string((cpuTime()-captureCpuStart)/10000));
        PROCESS_MEMORY_COUNTERS mem{};mem.cb=sizeof(mem);
        if(GetProcessMemoryInfo(GetCurrentProcess(),&mem,sizeof(mem)))logRun("Capture app peak working set MiB="+std::to_string(mem.PeakWorkingSetSize/(1024.0*1024.0)));
        if(stats.performanceGaps()>total/10)r->recordingNote+=L"Frame limits detected; see Log. ";
        if(needAudio&&existsFile(dest)&&fs::file_size(dest)>256)keepVideo=true;
        if(audio){audio->waitReady();audio->finish();}
        joinDirect(false);
        if(g.stopped.load())throw std::runtime_error("Canceled.");
        if(j.audioMode==geo::AudioMode::DirectShow){
            appendLog(j.log,dshowLog,L"DirectShow audio capture");
            if(!directError.empty()||directCode!=0||!existsFile(dshowFile)||fs::file_size(dshowFile)<=44)
                throw std::runtime_error("DirectShow audio recording failed: "+directError);
        }
        std::error_code ec;
        if(!existsFile(dest)||fs::file_size(dest)<256)throw std::runtime_error("Live MP4 is missing or incomplete.");
        {
            DWORD code=0;
            if(needAudio){
                keepVideo=true;postPhase(L"Synchronizing captured audio...");
                if(audio){
                    std::vector<std::wstring> paths;
                    for(const auto& p:audio->files()){
                        if(!existsFile(p)||fs::file_size(p)<=44)throw std::runtime_error("Requested WASAPI audio is missing.");
                        paths.push_back(p.wstring());
                    }
                    code=run(j.ffmpeg,geo::audioMuxArgs(videoOnly.wstring(),paths,0,j.cfg.duration,j.file.wstring(),j.cfg.audioKbps),partial,90+j.cfg.duration);
                }else{
                    // DirectShow doesn't expose the native WASAPI clock here. Align
                    // using process launch time, and report the approximation.
                    int delay=int(std::clamp<int64_t>((directLaunch-j.firstClock)/10000,0,int64_t(j.cfg.duration)*1000));
                    logRun("DirectShow audio launch offset ms="+std::to_string(delay)+" (device startup delay is not measured)");
                    std::vector<std::wstring> args={L"-hide_banner",L"-loglevel",L"warning",L"-y",L"-i",videoOnly.wstring(),L"-i",dshowFile.wstring(),
                        L"-map",L"0:v:0",L"-map",L"1:a:0",L"-c:v",L"copy",L"-af",L"adelay="+std::to_wstring(delay)+L":all=1,apad",
                        L"-c:a",L"aac",L"-b:a",std::to_wstring(j.cfg.audioKbps)+L"k",L"-t",std::to_wstring(j.cfg.duration),L"-movflags",L"+faststart",j.file.wstring()};
                    code=run(j.ffmpeg,args,partial,90+j.cfg.duration);
                }
                appendLog(j.log,partial,L"Region audio mux");
                if(code)throw std::runtime_error("Audio mux failed. Video-only recovery was retained.");
            }
            if(g.stopped.load())throw std::runtime_error("Canceled.");
            postPhase(L"Verifying region recording...");
            if(verifyClip(j,partial)){
                r->success=true;r->encoder=usedEncoder;r->message=mask.empty()?L"Exact rectangle MP4 saved.":L"Exact brush MP4 saved.";
                keepVideo=false;fs::remove(videoOnly,ec);
                if(needAudio&&quietAudio(j,j.file,partial,L"Final audio level"))r->recordingNote+=L"Audio track quiet; see Log. ";
            }else{
                keepVideo=needAudio;
            }
        }
        if(!r->success&&!g.stopped.load())throw std::runtime_error("Live recording failed verification. Refer to the diagnostic log.");
        if(r->success&&j.alphaWebm&&!mask.empty()&&!g.stopped.load()){
            postPhase(L"Exporting transparent WebM...",false,true);
            writeSelectionMask(alphaMask,rect,mask);
            auto code=run(j.ffmpeg,geo::region::maskAlphaArgs(j.cfg,alphaMask.wstring(),j.file.wstring(),webmTemp.wstring()),partial,
                std::clamp(j.cfg.duration*24+60,180,7200));
            appendLog(j.log,partial,L"Transparent WebM export");
            bool alphaOk=code==0&&!g.stopped.load()&&existsFile(webmTemp)&&fs::file_size(webmTemp)>256;
            if(alphaOk){
                // Explicitly use libvpx decoder: native VP9 decoder may discard alpha.
                auto alphaCode=run(j.ffmpeg,{L"-v",L"error",L"-c:v",L"libvpx-vp9",L"-i",webmTemp.wstring(),L"-vf",L"alphaextract",L"-frames:v",L"1",L"-an",L"-f",L"null",L"-"},partial,30);
                appendLog(j.log,partial,L"WebM alpha decode check");alphaOk=alphaCode==0;
            }
            if(alphaOk){fs::rename(webmTemp,webm,ec);alphaOk=!ec;}
            if(alphaOk)r->message+=L" Transparent WebM saved beside MP4.";
            else r->audioNote+=L"Optional transparent WebM could not be exported; verified MP4 was kept. ";
        }
        fs::remove(alphaMask,ec);
        if(r->success&&geo::quality::enabled(j.quality)&&!g.stopped.load()){
            enhanceVerifiedSource(j,*r,partial,hasNvencRuntime(),{});
            if(existsFile(webm))r->message+=L" Transparent WebM also saved.";
        }
    }catch(const std::exception& e){logRun(std::string("Native region error: ")+e.what());if(!r->success)r->message=widen(e.what());else r->audioNote+=L"Optional export or enhancement failed; verified MP4 retained. ";}
    if(telemetry){telemetry->finish();appendLog(j.log,telemetryPart,L"Per-process GPU engine samples");telemetry.reset();}
    if(j.brushProbe)j.brushProbe->stop=true;
    joinDirect(true);
    audio.reset();
    std::error_code ec;
    for(const auto& p:{alphaMask,partial,dshowFile,dshowLog,webmTemp,telemetryPart})fs::remove(p,ec);
    if(!r->success){
        fs::remove(j.file,ec);
        if(g.stopped.load()){r->canceled=true;r->message=L"Recording canceled.";keepVideo=false;}
        if(!keepVideo)fs::remove(videoOnly,ec);
        else r->message+=L" Video-only recovery: "+videoOnly.filename().wstring();
    }
    if(PostMessageW(g.win,WM_DONE,0,reinterpret_cast<LPARAM>(r.get())))r.release();
}
