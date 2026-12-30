#include "../src/face_continuity.hpp"
#include "../src/face_timeline.hpp"
#include "../src/face_encode.hpp"
#include "../src/native_encode.hpp"
#include "../src/quality.hpp"
#include <cmath>
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
int main(int argc,char** argv){
    if(argc!=3)return 2;
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    std::filesystem::path p=argv[2];std::string mode=argv[1];
    using namespace geo::face;
    constexpr int fps=15,slots=75,pixels=96*64;
    auto target=[](int slot){return (slot>=5&&slot<20)||(slot>=35&&slot<60);};
    const auto video=(p/"video.mp4").wstring(),dest=(p/"out.mp4").wstring();
    const auto full=(p/"full.wav").wstring(),other=(p/"other.wav").wstring(),compact=(p/"compact.wav").wstring();
    std::vector<std::wstring> args;
    if(mode=="encode"){
        geo::CaptureConfig c;c.width=96;c.height=64;c.fps=fps;c.duration=10;c.maxHeight=0;c.qualityCrf=15;
        args=geo::region::streamEncodeArgs(c,L"libx264",video);
    }else if(mode=="black"||mode=="freeze"||mode=="compact"){
        auto emit=[](const auto& v){std::cout.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(uint32_t));};
        if(mode=="compact"){
            for(int slot=0;slot<slots;++slot)if(target(slot))emit(std::vector<uint32_t>(pixels,slot<20?0xff00ff00:0xff0000ff));
        }else{
            FullFrameComposer composer(mode=="black"?ContinuityMode::Black:ContinuityMode::Freeze,pixels);
            // Misses deliberately have no marker; the composer must fill gaps.
            for(int slot=0;slot<slots;++slot)if(target(slot))composer.submit(slot,std::vector<uint32_t>(pixels,slot<20?0xff00ff00:0xff0000ff),emit);
            composer.fillUntil(slots,emit);
        }
        return 0;
    }else if(mode=="wav"){
        auto source=p/"source.wav";Timeline t;
        std::vector<uint8_t> fmt={1,0,1,0,0x80,0xbb,0,0,0,0x77,1,0,2,0,16,0};
        {
            geo::WaveWriter w(source,fmt,48000,2,slots*3200);
            geo::WaveWriter w2(p/"mic.wav",fmt,48000,2,slots*3200);
            for(int slot=0;slot<slots;++slot){
                if(target(slot))t.accept(slot);
                std::vector<int16_t> a(3200),b(3200);
                for(int i=0;i<3200;++i){
                    double time=(slot*3200+i)/48000.0;
                    a[i]=int16_t(10000*std::sin(6.2831853*(target(slot)?440:1000)*time));
                    b[i]=int16_t(6000*std::sin(6.2831853*1500*time));
                }
                w.packet(slot*3200,reinterpret_cast<uint8_t*>(a.data()),a.size(),false);
                w2.packet(slot*3200,reinterpret_cast<uint8_t*>(b.data()),b.size(),false);
            }
        }
        cutWave(source,p/"full.wav",fullTimeline(slots),fps);
        cutWave(p/"mic.wav",p/"other.wav",fullTimeline(slots),fps);
        cutWave(source,p/"compact.wav",t,fps);return 0;
    }else if(mode=="muxfull")args=muxArgs(video,{full,other},slots,fps,128,dest);
    else if(mode=="muxcompact")args=muxArgs(video,{compact},40,fps,128,dest);
    else if(mode=="audio")args=audioOnlyArgs({full,other},slots,fps,128,(p/"continuous.m4a").wstring());
    else if(mode=="validate_audio"||mode=="validate_full"||mode=="validate_compact"){
        std::string input((std::istreambuf_iterator<char>(std::cin)),{});auto ps=geo::parseFfprobeCompact(input);
        if(mode=="validate_audio")return !validAudioOnly(ps,5);
        int frames=mode=="validate_full"?75:40;
        return !(ps.nbFrames==frames&&geo::quality::validOutput(ps,double(frames)/fps,true,"h264",96,64,fps,false)&&(mode!="validate_full"||fullAudioVideoTiming(ps,5)));
    }else return 3;
    for(auto& arg:args)std::cout<<std::string(arg.begin(),arg.end())<<'\0';
}
