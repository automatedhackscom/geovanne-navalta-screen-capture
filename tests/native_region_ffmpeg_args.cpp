#include "../src/freehand.hpp"
#include "../src/native_encode.hpp"
#include <iostream>
#include <fstream>
#include <filesystem>
int main(int argc,char** argv){
    if(argc!=5)return 2;
    std::string mode=argv[1];
    auto wide=[](const char* p){return std::filesystem::path(p).wstring();};
    geo::CaptureConfig c;c.width=102;c.height=100;c.fps=15;c.duration=2;c.maxHeight=0;c.kbps=2000;
    if(mode=="frames"){
        // Physical coordinates intentionally negative, odd bounding box. Red
        // external sentinel MUST be removed; interior green; padding black.
        using namespace geo::region;
        Rect r{-101,-99,0,0};
        std::vector<Point> path{{-101,-99},{0,-99},{0,0},{-45,0},{-45,-40},{-101,-40}};
        auto mask=buildMask(path,r);
        std::vector<uint32_t> frame(size_t(c.width)*c.height,0);
        for(int y=0;y<r.height();++y)for(int x=0;x<r.width();++x){
            uint8_t a=mask[size_t(y)*r.width()+x];
            uint32_t pixel=a?0x0000FF00:0x00FF0000;
            frame[size_t(y)*c.width+x]=maskedPixel(pixel,a);
        }
        std::ofstream file(argv[2],std::ios::binary);
        for(int i=0;i<c.duration*c.fps;++i)file.write(reinterpret_cast<const char*>(frame.data()),frame.size()*4);
        return file?0:3;
    }
    auto args=mode=="mp4"?geo::region::rawEncodeArgs(c,L"libx264",wide(argv[2]),wide(argv[3])):
        geo::region::alphaEncodeArgs(c,wide(argv[2]),wide(argv[3]),wide(argv[4]));
    for(auto& a:args){auto str=std::filesystem::path(a).string();std::cout.write(str.data(),str.size());std::cout.put('\0');}
}
