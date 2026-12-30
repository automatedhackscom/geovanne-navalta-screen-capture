#pragma once
#include "core.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace geo::quality {
// Mode 0 leaves every legacy capture control in charge. Other modes acquire
// native pixels at a higher source quality, and then produce a second MP4.
struct Options {
    int mode=2;       // Original, Balanced, High, Ultra
    int codec=0;      // H.264, HEVC, AV1 (final only)
    int resolution=0; // Native source, 1080, 1440, 2160 target height
    int sharpen=1;    // Off, Light, Moderate, Adaptive (upscale only)
    bool color=false,denoise=false,chroma444=false,keepOriginal=true;
    int customWidth=1920,customHeight=1080,scalingMode=0; // Fit, Fill, Stretch, Pad
    bool operator==(const Options&) const=default;
};
inline Options normalized(Options q){
    q.mode=std::clamp(q.mode,0,3);q.codec=std::clamp(q.codec,0,2);
    q.resolution=std::clamp(q.resolution,0,4);q.sharpen=std::clamp(q.sharpen,0,3);
    q.customWidth=std::clamp(q.customWidth,32,4096)/2*2;
    q.customHeight=std::clamp(q.customHeight,32,4096)/2*2;
    q.scalingMode=std::clamp(q.scalingMode,0,3);
    return q;
}
inline bool enabled(const Options& q){return q.mode!=0;}
inline int sourceCrf(const Options& q){return q.mode==1?16:q.mode==2?14:12;}
inline int finalCrf(const Options& q){return q.mode==1?21:q.mode==2?17:14;}
inline const wchar_t* modeLabel(int mode){
    switch(mode){case 0:return L"Original";case 1:return L"Balanced";case 3:return L"Ultra";default:return L"High";}
}
inline void configureSource(CaptureConfig& c,const Options& q){
    if(!enabled(q))return;
    c.maxHeight=0;c.qualityCrf=sourceCrf(q);c.chroma444=q.chroma444;c.audioKbps=192;
}
inline std::pair<int,int> outputSize(int w,int h,const Options& q){
    if(w<2||h<2)throw std::runtime_error("Invalid source dimensions.");
    if(q.resolution==0)return {w-w%2,h-h%2};
    if(q.resolution==4){
        auto v=normalized(q);
        if(v.scalingMode!=0)return {v.customWidth,v.customHeight};
        const double ratio=std::min(double(v.customWidth)/w,double(v.customHeight)/h);
        return {std::max(2,int(w*ratio+1e-7)/2*2),std::max(2,int(h*ratio+1e-7)/2*2)};
    }
    const int heights[]={0,1080,1440,2160};
    const int th=heights[normalized(q).resolution];
    // Fit inside the corresponding UHD canvas; avoid stretching panoramic or portrait sources.
    const int maxW=th*16/9;
    const double scale=std::min(double(th)/h,double(maxW)/w);
    const int ow=std::max(2,int(w*scale)/2*2),oh=std::max(2,int(h*scale)/2*2);
    return {ow,oh};
}
inline std::string expectedCodec(int codec){return codec==1?"hevc":codec==2?"av1":"h264";}
inline std::vector<std::wstring> candidates(int choice,bool nvenc,int codec,bool chroma444){
    const std::wstring cpu=codec==1?L"libx265":codec==2?L"libaom-av1":L"libx264";
    if(chroma444||choice==1)return {cpu};
    std::wstring prefix=codec==1?L"hevc":codec==2?L"av1":L"h264";
    std::vector<std::wstring> out;
    if(choice==0||choice==3)out.push_back(prefix+L"_qsv");
    if(nvenc&&(choice==0||choice==2))out.push_back(prefix+L"_nvenc");
    if(choice==0||choice==4)out.push_back(prefix+L"_amf");
    out.push_back(cpu);return out;
}
inline std::wstring filterGraph(int w,int h,int ow,int oh,const Options& q,const std::wstring& enc){
    std::wstring f;
    auto add=[&](const std::wstring& v){if(!f.empty())f+=L",";f+=v;};
    int scaleW=ow,scaleH=oh,sourceW=w,sourceH=h;
    auto v=normalized(q);
    if(v.resolution==4&&v.scalingMode==1){
        // Crop at source resolution first to avoid massive intermediate frames
        // when a tiny portrait region is fitted into a wide landscape canvas.
        if(int64_t(w)*oh>int64_t(h)*ow)sourceW=std::max(2,int(int64_t(h)*ow/oh)/2*2);
        else if(int64_t(w)*oh<int64_t(h)*ow)sourceH=std::max(2,int(int64_t(w)*oh/ow)/2*2);
        if(sourceW!=w||sourceH!=h)
            add(L"crop="+std::to_wstring(sourceW)+L":"+std::to_wstring(sourceH)+L":(in_w-out_w)/2:(in_h-out_h)/2");
    }else if(v.resolution==4&&v.scalingMode==3){
        auto fit=v;fit.scalingMode=0;
        auto size=outputSize(w,h,fit);scaleW=size.first;scaleH=size.second;
    }
    if(sourceW!=scaleW||sourceH!=scaleH)add(L"scale="+std::to_wstring(scaleW)+L":"+std::to_wstring(scaleH)+L":flags=lanczos");
    if(q.denoise)add(L"hqdn3d=1.0:1.0:2.0:2.0");
    if(q.sharpen==1||(q.sharpen==3&&(scaleW>sourceW||scaleH>sourceH)))add(L"unsharp=5:5:0.35:5:5:0.0");
    if(q.sharpen==2)add(L"unsharp=5:5:0.65:5:5:0.0");
    if(q.color)add(L"eq=contrast=1.02:saturation=1.03");
    if(v.resolution==4&&v.scalingMode==3&&(scaleW!=ow||scaleH!=oh))
        add(L"pad="+std::to_wstring(ow)+L":"+std::to_wstring(oh)+L":(out_w-in_w)/2:(out_h-in_h)/2:color=black");
    add(L"setsar=1");add(L"format="+qualityPixelFormat(enc,q.chroma444));
    return f;
}
inline std::vector<std::wstring> enhanceArgs(const Options& q,int w,int h,int fps,const std::wstring& enc,
                                             const std::wstring& source,const std::wstring& dest,bool probe=false){
    auto [ow,oh]=outputSize(w,h,q);
    std::vector<std::wstring> a={L"-hide_banner",L"-loglevel",L"warning",L"-y",L"-i",source,
        L"-map",L"0:v:0",L"-vf",filterGraph(w,h,ow,oh,q,enc)};
    if(probe)a.insert(a.end(),{L"-an",L"-frames:v",L"8"});
    else a.insert(a.end(),{L"-map",L"0:a:0?",L"-c:a",L"copy",L"-progress",L"pipe:1",L"-nostats"});
    auto args=qualityEncoderArgs(enc,finalCrf(q),fps,q.chroma444,false);
    a.insert(a.end(),args.begin(),args.end());
    if(enc.starts_with(L"hevc_")||enc==L"libx265")a.insert(a.end(),{L"-tag:v",L"hvc1"});
    a.insert(a.end(),{L"-movflags",L"+faststart",L"-f",L"mp4",dest});
    return a;
}
inline double rational(const std::string& value){
    try{auto slash=value.find('/');if(slash==std::string::npos)return std::stod(value);
        double denom=std::stod(value.substr(slash+1));return denom>0?std::stod(value.substr(0,slash))/denom:0;
    }catch(...){return 0;}
}
inline bool validOutput(const ProbeSummary& p,double duration,bool audio,std::string codec,int w,int h,int fps,bool chroma444){
    if(!p.hasVideo||p.videoCodec!=codec||p.width!=w||p.height!=h||p.nbFrames<=0)return false;
    auto isDurationClose=[&](double seconds){return std::isfinite(seconds)&&std::abs(seconds-duration)<=0.35;};
    if(!isDurationClose(p.formatDuration)||!isDurationClose(p.videoDuration))return false;
    if(audio!=p.hasAudio||(audio&&(p.audioCodec!="aac"||!isDurationClose(p.audioDuration))))return false;
    if(chroma444&&p.pixelFormat!="yuv444p")return false;
    if(!chroma444&&p.pixelFormat!="yuv420p"&&p.pixelFormat!="nv12")return false;
    const double rate=rational(p.averageFrameRate.empty()?p.frameRate:p.averageFrameRate);
    return std::isfinite(rate)&&std::abs(rate-fps)<=0.5&&p.nbFrames>=int(std::ceil((duration-0.35)*fps));
}
// FFmpeg reports microseconds in out_time_us. Ignore incomplete/malformed lines.
inline int progressPercent(std::string_view text,int duration){
    if(duration<=0)return 0;
    int best=0;
    while(!text.empty()){
        auto end=text.find('\n');if(end==std::string_view::npos)break;
        auto line=text.substr(0,end);text.remove_prefix(end+1);
        if(!line.starts_with("out_time_us="))continue;
        try{size_t consumed=0;auto v=std::stoll(std::string(line.substr(12)),&consumed);
            const auto payload=line.substr(12);
            if(v>=0&&(consumed==payload.size()||(consumed+1==payload.size()&&payload.back()=='\r')))best=std::max(best,int(std::min(99.0,100.0*v/(duration*1000000.0))));
        }catch(...){}
    }
    return best;
}
}
