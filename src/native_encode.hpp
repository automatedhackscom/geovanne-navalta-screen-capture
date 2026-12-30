#pragma once
#include "core.hpp"
namespace geo::region {
inline std::vector<std::wstring> rawInputArgs(const CaptureConfig& c,const std::wstring& raw){
    return {L"-hide_banner",L"-loglevel",L"warning",L"-y",L"-f",L"rawvideo",L"-pixel_format",L"bgra",
        L"-video_size",std::to_wstring(c.width)+L"x"+std::to_wstring(c.height),L"-framerate",std::to_wstring(c.fps),L"-i",raw};
}
inline std::vector<std::wstring> rawEncodeArgs(const CaptureConfig& c,const std::wstring& enc,const std::wstring& raw,const std::wstring& dest){
    auto a=rawInputArgs(c,raw);auto [w,h]=targetSize(c);
    auto fmt=capturePixelFormat(c,enc);
    // Input already padded with black, never extend capture bounds to make them even.
    a.insert(a.end(),{L"-an",L"-map",L"0:v:0",L"-vf",L"scale="+std::to_wstring(w)+L":"+std::to_wstring(h)+L":flags=lanczos,format="+fmt});
    auto e=captureEncoderArgs(c,enc);a.insert(a.end(),e.begin(),e.end());
    a.insert(a.end(),{L"-t",std::to_wstring(c.duration),L"-progress",L"pipe:1",L"-nostats",L"-movflags",L"+faststart",L"-f",L"mp4",dest});return a;
}
inline std::vector<std::wstring> alphaEncodeArgs(const CaptureConfig& c,const std::wstring& raw,const std::wstring& mp4,const std::wstring& dest){
    auto a=rawInputArgs(c,raw);auto [w,h]=targetSize(c);
    a.insert(a.end(),{L"-i",mp4,L"-map",L"0:v:0",L"-map",L"1:a:0?",L"-vf",L"scale="+std::to_wstring(w)+L":"+std::to_wstring(h)+L":flags=bicubic,format=yuva420p",
        L"-c:v",L"libvpx-vp9",L"-b:v",L"0",L"-crf",L"18",L"-deadline",L"good",L"-cpu-used",L"4",L"-auto-alt-ref",L"0",
        L"-c:a",L"libopus",L"-t",std::to_wstring(c.duration),L"-f",L"webm",dest});return a;
}
// No full-recording raw spool: feed a finite, timestamped BGRA pipe.
inline std::vector<std::wstring> streamEncodeArgs(const CaptureConfig& c,const std::wstring& enc,const std::wstring& dest){
    auto a=rawEncodeArgs(c,enc,L"pipe:0",dest);
    auto [w,h]=targetSize(c);
    if(w==c.width&&h==c.height){auto vf=std::find(a.begin(),a.end(),L"-vf");if(vf!=a.end()&&vf+1!=a.end())*(vf+1)=L"format="+capturePixelFormat(c,enc);}

    a.insert(a.begin()+1,L"-nostdin");
    auto it=std::find(a.begin(),a.end(),L"-t");
    a.insert(it,{L"-frames:v",std::to_wstring(c.duration*c.fps),L"-bf",L"0"});
    if(enc==L"libx264"){
        it=std::find(a.begin(),a.end(),L"-t");
        a.insert(it,{L"-tune",L"zerolatency",L"-threads",L"4"});
    }
    return a;
}
inline std::vector<std::wstring> streamProbeArgs(const CaptureConfig& c,const std::wstring& enc){
    auto a=encoderProbeArgs(c,enc);
    auto it=std::find(a.begin()+5,a.end(),L"-f");
    // Output format is the last -f (the first describes the synthetic input).
    for(auto n=a.begin();n!=a.end();++n)if(*n==L"-f")it=n;
    a.insert(it,{L"-bf",L"0"});
    if(enc==L"libx264"){
        for(auto n=a.begin();n!=a.end();++n)if(*n==L"-f")it=n;
        a.insert(it,{L"-tune",L"zerolatency",L"-threads",L"4"});
    }
    return a;
}
// Reconstruct alpha from the one immutable selection mask rather than keeping
// a second raw video. MP4 RGB is already masked; transparent pixels never expose
// the source exterior. Alpha comes from the exact same mask and even padding.
inline std::vector<std::wstring> maskAlphaArgs(const CaptureConfig& c,const std::wstring& mask,const std::wstring& mp4,const std::wstring& dest){
    auto [w,h]=targetSize(c);
    auto graph=L"[0:v]format=yuva420p[v];[1:v]scale="+std::to_wstring(w)+L":"+std::to_wstring(h)+L":flags=neighbor,format=gray[m];[v][m]alphamerge[out]";
    return {L"-hide_banner",L"-loglevel",L"warning",L"-y",L"-i",mp4,L"-loop",L"1",L"-framerate",std::to_wstring(c.fps),L"-i",mask,
        L"-filter_complex_threads",L"1",L"-filter_complex",graph,L"-map",L"[out]",L"-map",L"0:a:0?",
        L"-c:v",L"libvpx-vp9",L"-b:v",L"0",L"-crf",L"18",L"-deadline",L"good",L"-cpu-used",L"4",L"-auto-alt-ref",L"0",
        L"-c:a",L"libopus",L"-t",std::to_wstring(c.duration),L"-f",L"webm",dest};
}
}
