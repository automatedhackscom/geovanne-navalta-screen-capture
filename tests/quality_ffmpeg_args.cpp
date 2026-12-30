// Portable CLI bridge for integration tests: emits the actual production FFmpeg
// argument strings, or validates actual ffprobe metadata using the production validator.
#include "../src/quality.hpp"
#include <iostream>
int main(int argc,char** argv){
    if(argc<2)return 2;
    using namespace geo;namespace q=geo::quality;
    std::string action=argv[1];
    if(action=="capture"&&argc==5){
        CaptureConfig c;c.width=160;c.height=90;c.duration=2;c.fps=24;
        if(std::stoi(argv[2]))c.audio=L"Fake input";
        c.qualityCrf=14;c.maxHeight=0;c.audioKbps=192;
        std::wstring dst(argv[3],argv[3]+std::char_traits<char>::length(argv[3]));
        auto args=captureArgs(c,L"libx264",dst,std::stoi(argv[4])!=0);
        if(!validCaptureCommand(args,c,std::stoi(argv[4])!=0))return 3;
        for(auto& a:args){for(wchar_t ch:a)std::cout<<static_cast<char>(ch);std::cout<<'\0';}
        return 0;
    }
    if(action=="encode"&&(argc==9||argc==12)){
        q::Options o;o.codec=std::stoi(argv[2]);o.chroma444=std::stoi(argv[3])!=0;
        o.sharpen=std::stoi(argv[4]);o.color=true;o.denoise=true;
        std::wstring src(argv[5],argv[5]+std::char_traits<char>::length(argv[5]));
        std::wstring dst(argv[6],argv[6]+std::char_traits<char>::length(argv[6]));
        o.resolution=std::stoi(argv[7]);
        if(argc==12){o.customWidth=std::stoi(argv[9]);o.customHeight=std::stoi(argv[10]);o.scalingMode=std::stoi(argv[11]);}
        auto encoder=q::candidates(1,false,o.codec,o.chroma444).front();
        for(auto& a:q::enhanceArgs(o,160,90,24,encoder,src,dst,std::stoi(argv[8])!=0)){
            for(wchar_t ch:a)std::cout<<static_cast<char>(ch);
            std::cout<<'\0';
        }
        return 0;
    }
    if(action=="validate"&&(argc==7||argc==8)){
        std::string input((std::istreambuf_iterator<char>(std::cin)),{});
        return q::validOutput(parseFfprobeCompact(input),2,argc==7||std::stoi(argv[7])!=0,q::expectedCodec(std::stoi(argv[2])),std::stoi(argv[4]),std::stoi(argv[5]),24,std::stoi(argv[3])!=0)==(std::stoi(argv[6])!=0)?0:1;
    }
    return 2;
}
