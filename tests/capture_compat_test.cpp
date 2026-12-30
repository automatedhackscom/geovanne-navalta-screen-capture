#include "../src/ffmpeg_compat.hpp"
#include "../src/quality.hpp"
#include "../src/preferences.hpp"
#include <cassert>
#include <iostream>
int main(){
    using namespace geo;namespace q=geo::quality;
    CaptureConfig c;c.x=-500;c.y=20;c.width=160;c.height=90;c.duration=2;c.fps=24;
    for(bool hints:{true,false})for(bool audio:{false,true})for(auto encoder:{L"h264_qsv",L"libx264"}){
        c.audio=audio?L"Mic (USB)":L"";
        auto a=captureArgs(c,encoder,L"C:\\My Videos\\clip.mp4",hints);
        assert(validCaptureCommand(a,c,hints));
        assert(std::find(a.begin(),a.end(),L"-thread_queue_size")==a.end());
        assert(std::count(a.begin(),a.end(),L"-i")== (audio?2:1));
        assert((std::find(a.begin(),a.end(),L"-probesize")!=a.end())==hints);
        assert(validCaptureCommand(inputPreflightArgs(c,hints),c,hints));
        a.insert(a.end()-1,{L"-i",L"desktop"});assert(!validCaptureCommand(a,c,hints));
    }
    assert(compat::listed(" V..... libx264 H.264\n V....D h264_qsv QSV\n","libx264"));
    assert(!compat::listed(" V..... libx264rgb H.264\n","libx264"));
    assert(compat::listed(" D  gdigrab desktop\n D  dshow audio\n","gdigrab"));
    assert(compat::probeHintRejected("Option probesize cannot be applied to input url desktop"));
    assert(!compat::probeHintRejected("Error while opening encoder"));
    assert(compat::classify("Error parsing options for input file desktop.")==compat::Failure::Source);
    assert(compat::classify("Error while opening encoder")==compat::Failure::EncoderOrOther);
    q::Options opt;opt.resolution=4;opt.customWidth=320;opt.customHeight=240;
    assert((q::outputSize(160,90,opt)==std::pair{320,180}));
    assert((q::outputSize(90,160,opt)==std::pair{134,240}));
    for(int mode:{1,2,3}){
        opt.scalingMode=mode;assert((q::outputSize(160,90,opt)==std::pair{320,240}));
        auto f=q::filterGraph(160,90,320,240,opt,L"libx264");
        assert((f.find(L"crop=")!=std::wstring::npos)==(mode==1));
        assert((f.find(L"pad=")!=std::wstring::npos)==(mode==3));
        if(mode==1)assert(f.find(L"crop=120:90")!=std::wstring::npos);
        if(mode==3)assert(f.find(L"scale=320:180")!=std::wstring::npos);
    }
    opt.customWidth=4097;opt.customHeight=31;
    assert(q::normalized(opt).customWidth==4096&&q::normalized(opt).customHeight==32);
    Preferences p;p.quality=opt;p.quality=q::normalized(p.quality);
    assert(decodePreferences(encodePreferences(p))==p);
    std::cout<<"Capture compatibility and custom scaling tests passed.\n";
}
