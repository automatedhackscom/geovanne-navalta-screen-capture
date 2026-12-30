#include "../src/quality.hpp"
#include "../src/preferences.hpp"
#include <cassert>
#include <iostream>
#include <algorithm>
int main(){
    using namespace geo;
    namespace q=geo::quality;
    q::Options options;
    assert(options.mode==2&&options.keepOriginal);
    CaptureConfig legacy;auto changed=legacy;
    q::Options original;original.mode=0;q::configureSource(changed,original);
    assert(changed.maxHeight==legacy.maxHeight&&changed.qualityCrf==-1&&changed.audioKbps==128);
    q::configureSource(changed,options);
    assert(changed.maxHeight==0&&changed.qualityCrf==14&&changed.audioKbps==192);
    auto contains=[](const auto& a,const auto& v){return std::find(a.begin(),a.end(),v)!=a.end();};
    auto args=captureArgs(changed,L"libx264",L"source.mp4");
    assert(contains(args,L"-crf")&&!contains(args,L"-maxrate")&&contains(args,L"14"));
    assert(contains(captureArgs(legacy,L"libx264",L"source.mp4"),L"-maxrate"));
    assert(contains(encoderProbeArgs(changed,L"h264_qsv"),L"-global_quality"));
    assert(contains(encoderProbeArgs(changed,L"h264_qsv"),L"nv12"));
    assert(contains(encoderProbeArgs(changed,L"h264_nvenc"),L"-cq"));
    assert(contains(encoderProbeArgs(changed,L"h264_amf"),L"-qp_i"));
    assert((q::outputSize(1920,1080,options)==std::pair{1920,1080}));
    options.resolution=3;
    assert((q::outputSize(1920,1080,options)==std::pair{3840,2160}));
    assert((q::outputSize(3840,1080,options)==std::pair{3840,1080}));
    assert((q::outputSize(720,1280,options)==std::pair{1214,2160}));
    options.resolution=0;assert((q::outputSize(801,601,options)==std::pair{800,600}));
    for(int codec=0;codec<3;++codec){
        auto c=q::candidates(0,false,codec,false);
        assert(c.size()==3&&c.back()==q::candidates(1,true,codec,false).front());
        for(auto& e:c)assert(!e.ends_with(L"_nvenc"));
        auto a=q::candidates(2,false,codec,false);assert(a.size()==1&&a.front()==c.back());
        auto b=q::candidates(0,true,codec,true);assert(b.size()==1&&b.front()==c.back());
        auto out=q::enhanceArgs(options,640,360,30,c.back(),L"original.mp4",L"temporary.mp4");
        assert(contains(out,L"0:a:0?")&&contains(out,L"copy")&&contains(out,L"pipe:1"));
        assert(out.back()==L"temporary.mp4");
        if(codec==1)assert(contains(out,L"hvc1"));
    }
    options.chroma444=true;q::configureSource(changed,options);
    assert(capturePixelFormat(changed,L"libx264")==L"yuv444p");
    auto filter=q::filterGraph(640,360,1280,720,options,L"libx264");
    assert(filter.find(L"flags=lanczos")!=std::wstring::npos&&filter.find(L"unsharp")!=std::wstring::npos&&filter.find(L"format=yuv444p")!=std::wstring::npos);
    options.sharpen=3;
    assert(q::filterGraph(640,360,640,360,options,L"libx264").find(L"unsharp")==std::wstring::npos);
    assert(q::filterGraph(640,360,1280,720,options,L"libx264").find(L"unsharp")!=std::wstring::npos);
    options.sharpen=0;options.color=false;options.denoise=false;
    filter=q::filterGraph(640,360,640,360,options,L"libx264");
    assert(filter==L"setsar=1,format=yuv444p");
    auto ps=parseFfprobeCompact("stream|codec_name=av1|codec_type=video|width=640|height=360|pix_fmt=yuv444p|r_frame_rate=30/1|avg_frame_rate=30/1|duration=10.0|nb_frames=300\nstream|codec_name=aac|codec_type=audio|duration=10.0\nformat|duration=10.0\n");
    assert(q::validOutput(ps,10,true,"av1",640,360,30,true));
    assert(!q::validOutput(ps,10,true,"h264",640,360,30,true));
    assert(!q::validOutput(ps,10,true,"av1",640,362,30,true));
    assert(!q::validOutput(ps,10,false,"av1",640,360,30,true));
    assert(!q::validOutput(ps,10,true,"av1",640,360,60,true));
    assert(!q::validOutput(ps,10,true,"av1",640,360,30,false));
    ps.nbFrames=0;assert(!q::validOutput(ps,10,true,"av1",640,360,30,true));
    assert(q::progressPercent("out_time_us=5000000\nprogress=continue\n",10)==50);
    assert(q::progressPercent("out_time_us=N/A\nout_time_us=999999999\n",10)==99);
    assert(q::progressPercent("out_time_us=5000000",10)==0);
    assert(q::progressPercent("out_time_us=5000000oops\n",10)==0);
    assert(q::progressPercent("out_time_us=5000000\r\n",10)==50);
    Preferences p;p.quality={3,2,3,2,true,true,true,false};assert(decodePreferences(encodePreferences(p))==p);
    assert(decodePreferences("schema=1\n").quality==q::Options{});
    assert(decodePreferences("schema=1\nquality_mode=99\nquality_codec=-1\nquality_keep_original=8\n",p).quality==p.quality);
    std::cout<<"Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.\n";
}
