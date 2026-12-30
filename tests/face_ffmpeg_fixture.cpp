#include "../src/face_encode.hpp"
#include "../src/face_timeline.hpp"
#include "../src/native_encode.hpp"
#include "../src/quality.hpp"
#include <iostream>
#include <filesystem>
#include <iterator>
#include <cmath>
int main(int argc,char** argv){
    if(argc!=3)return 2;
    std::filesystem::path p=argv[2];std::string mode=argv[1];
    auto video=(p/"video.mp4").wstring(), cut=(p/"cut.wav").wstring(), dest=(p/"out.mp4").wstring();
    std::vector<std::wstring> args;
    if(mode=="encode"){
        geo::CaptureConfig c;c.width=96;c.height=64;c.fps=15;c.duration=10;c.maxHeight=0;c.qualityCrf=15;
        args=geo::region::streamEncodeArgs(c,L"libx264",video);
    }else if(mode=="mux"){
        args=geo::face::muxArgs(video,{cut},45,15,128,dest);
    }else if(mode=="validate"){
        std::string meta((std::istreambuf_iterator<char>(std::cin)),{});
        auto data=geo::parseFfprobeCompact(meta);
        return !(data.nbFrames==45&&geo::quality::validOutput(data,3,true,"h264",96,64,15,false));
    }else if(mode=="wav"){
        geo::face::Timeline t;
        std::vector<uint8_t> fmt={1,0,1,0,0x80,0xbb,0,0,0,0x77,1,0,2,0,16,0};
        auto source=p/"source.wav";
        {
            geo::WaveWriter w(source,fmt,48000,2,75*3200);
            for(int slot=0;slot<75;++slot){
                bool selected=slot<15||(slot>=30&&slot<60);
                if(selected)t.accept(slot);
                std::vector<int16_t> a(3200);
                for(int i=0;i<3200;++i)a[i]=int16_t(10000*std::sin(6.2831853*(selected?440:1000)*(slot*3200+i)/48000.0));
                w.packet(slot*3200,reinterpret_cast<uint8_t*>(a.data()),a.size(),false);
            }
        }
        geo::face::cutWave(source,p/"cut.wav",t,15);return 0;
    }else return 3;
    for(auto& arg:args){std::cout<<std::string(arg.begin(),arg.end())<<'\0';}
}
