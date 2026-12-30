#pragma once
#include "core.hpp"
#include <cmath>
namespace geo::face {
inline std::vector<std::wstring> muxArgs(const std::wstring& video,const std::vector<std::wstring>& cuts,int frames,int fps,int kbps,const std::wstring& dest){
    if(cuts.empty()||cuts.size()>2||frames<=0||fps<=0)throw std::runtime_error("Invalid compact face audio settings.");
    std::vector<std::wstring> args={L"-hide_banner",L"-loglevel",L"warning",L"-y",L"-i",video};
    for(auto& cut:cuts)args.insert(args.end(),{L"-i",cut});
    args.insert(args.end(),{L"-map",L"0:v:0",L"-c:v",L"copy"});
    if(cuts.size()==2)args.insert(args.end(),{L"-filter_complex",L"[1:a][2:a]amix=inputs=2:duration=shortest:normalize=1[a]",L"-map",L"[a]"});
    else args.insert(args.end(),{L"-map",L"1:a:0"});
    args.insert(args.end(),{L"-c:a",L"aac",L"-ar",L"48000",L"-b:a",std::to_wstring(kbps)+L"k",L"-t",std::to_wstring(double(frames)/fps),L"-movflags",L"+faststart",dest});
    return args;
}
// Independent continuous audio, mixed using the same WASAPI source clock.
inline std::vector<std::wstring> audioOnlyArgs(const std::vector<std::wstring>& cuts,int frames,int fps,int kbps,const std::wstring& dest){
    if(cuts.empty()||cuts.size()>2||frames<=0||fps<=0)throw std::runtime_error("Invalid continuous audio settings.");
    std::vector<std::wstring> args={L"-hide_banner",L"-loglevel",L"warning",L"-y"};
    for(auto& cut:cuts)args.insert(args.end(),{L"-i",cut});
    if(cuts.size()==2)args.insert(args.end(),{L"-filter_complex",L"[0:a][1:a]amix=inputs=2:duration=shortest:normalize=1[a]",L"-map",L"[a]"});
    else args.insert(args.end(),{L"-map",L"0:a:0"});
    args.insert(args.end(),{L"-vn",L"-c:a",L"aac",L"-ar",L"48000",L"-b:a",std::to_wstring(kbps)+L"k",L"-t",std::to_wstring(double(frames)/fps),L"-movflags",L"+faststart",dest});
    return args;
}
inline bool fullAudioVideoTiming(const ProbeSummary& p,double seconds){
    auto close=[&](double d){return d>0&&std::abs(d-seconds)<=0.15;};
    return p.hasVideo&&p.hasAudio&&p.audioCodec=="aac"&&close(p.audioDuration)&&close(p.videoDuration)&&close(p.formatDuration);
}
inline bool validAudioOnly(const ProbeSummary& p,double seconds){
    auto close=[&](double d){return d>0&&std::abs(d-seconds)<=0.15;};
    return !p.hasVideo&&p.hasAudio&&p.audioCodec=="aac"&&p.streamCount==1&&close(p.audioDuration)&&close(p.formatDuration);
}
}
