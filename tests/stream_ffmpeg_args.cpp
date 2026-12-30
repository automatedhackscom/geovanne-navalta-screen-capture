#include "../src/native_encode.hpp"
#include "../src/quality.hpp"
#include "../src/freehand.hpp"
#include <iostream>
#include <fstream>
#include <cstring>
#include <string>
int main(int argc,char** argv){
    if(argc!=4)return 2;
    std::string mode=argv[1];
    geo::CaptureConfig c;c.width=102;c.height=100;c.duration=2;c.fps=15;c.maxHeight=0;c.qualityCrf=16;
    std::wstring p2(argv[2],argv[2]+strlen(argv[2])),p3(argv[3],argv[3]+strlen(argv[3]));
    std::vector<std::wstring> args;
    if(mode=="ten"){c.width=800;c.height=600;c.duration=10;c.fps=30;args=geo::region::streamEncodeArgs(c,L"libx264",p2);}
    else if(mode=="circles"){c.width=298;c.height=118;args=geo::region::streamEncodeArgs(c,L"libx264",p2);}
    else if(mode=="circles-enhance"){
        geo::quality::Options q;
        q.mode=2;q.codec=0;q.resolution=0;q.sharpen=1;
        args=geo::quality::enhanceArgs(q,298,118,15,L"libx264",p2,p3,false);
    }
    else if(mode=="stream")args=geo::region::streamEncodeArgs(c,L"libx264",p2);
    else if(mode=="alpha"){args=geo::region::maskAlphaArgs(c,p2,p3,p3+L".webm");}
    else return 2;
    for(auto& s:args){std::cout<<std::string(s.begin(),s.end())<<'\0';}
}
