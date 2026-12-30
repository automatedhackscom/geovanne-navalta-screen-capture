#include <cassert>
#include <iostream>
#include "../src/freehand.hpp"
#include "../src/native_encode.hpp"
#include "../src/preferences.hpp"
using namespace geo::region;
int main(){
    std::vector<Point> stroke;
    for(int x=0;x<=100;++x)appendDrawingPoint(stroke,{x,0});
    assert(stroke.size()==2);
    appendDrawingPoint(stroke,{100,100});appendDrawingPoint(stroke,{0,100});appendDrawingPoint(stroke,{0,0});
    assert(stroke.size()==5);
    assert(buildMask(stroke,{0,0,100,100})==buildMask({{0,0},{100,0},{100,100},{0,100}},{0,0,100,100}));
    appendDrawingPoint(stroke,{0,10});assert(stroke.size()==6); // reversal is not discarded

    Rect desktop{-1920,-100,3840,2160};
    std::vector<Point> path{{-120,-30},{-20,-30},{-20,70},{-75,70},{-75,10},{-120,10}};
    Rect b=pathBounds(path,desktop);
    assert((b==Rect{-120,-30,-20,70}));
    auto mask=buildMask(path,b);
    auto alpha=[&](int x,int y){return mask[size_t(y-b.top)*b.width()+x-b.left];};
    assert(alpha(-110,-20)==255);
    assert(alpha(-30,50)==255);
    assert(alpha(-110,50)==0);
    assert(alpha(-76,10)==0);
    assert(alpha(-75,10)>0);
    // Opposite orientation gives exact same result.
    std::reverse(path.begin(),path.end());assert(mask==buildMask(path,b));
    std::vector<Point> diamond{{0,40},{40,0},{80,40},{40,80}};
    auto db=pathBounds(diamond,desktop);auto dm=buildMask(diamond,db);
    assert(dm[0]==0&&dm[40*80+40]==255);
    bool smooth=false;for(auto a:dm)if(a>0&&a<255)smooth=true;assert(smooth);
    // Even-odd geometry is shared by visual preview and final output.
    std::vector<Point> crossing{{0,0},{80,80},{0,80},{80,0}};
    auto cm=buildMask(crossing,pathBounds(crossing,desktop));assert(cm[10*80+40]>0&&cm[40*80+5]==0);
    bool rejected=false;try{buildMask({{0,0},{40,40},{80,80}},{0,0,80,80});}catch(...){rejected=true;}assert(rejected);
    assert(maskedPixel(0xFFFF00FF,0)==0);
    assert(maskedPixel(0xFFFFFFFF,0,0x00123456)==0x00123456);
    assert(maskedPixel(0x00445566,255)==0xFF445566);
    assert(maskedPixel(0x00FFFFFF,128)==0x80808080);
    assert(evenPad(101)==102&&evenPad(100)==100);
    assert(spoolBytes(101,99,30,10)==uint64_t(102)*100*4*30*10);
    assert((clampPathPoint({-2000,2300},desktop)==Point{-1920,2160}));
    geo::CaptureConfig c;c.width=102;c.height=100;c.fps=30;c.duration=10;c.maxHeight=0;
    auto cmd=geo::command(rawEncodeArgs(c,L"libx264",L"source raw.bgra",L"output.mp4"));
    assert(cmd.find(L"gdigrab")==std::wstring::npos&&cmd.find(L"102x100")!=std::wstring::npos);
    assert(cmd.find(L"scale=102:100")!=std::wstring::npos);
    auto alphaCmd=geo::command(alphaEncodeArgs(c,L"source raw.bgra",L"output.mp4",L"alpha.webm"));
    assert(alphaCmd.find(L"libvpx-vp9")!=std::wstring::npos&&alphaCmd.find(L"yuva420p")!=std::wstring::npos);
    geo::Preferences pref;pref.freehandBackground=0x123456;
    assert(geo::decodePreferences(geo::encodePreferences(pref))==pref);
    pref.freehandAlpha=true;pref.freehandBackground=0;
    assert(geo::decodePreferences(geo::encodePreferences(pref))==pref);
    std::cout<<"Freehand geometry, physical bounds, masking, pad and raw encoder arguments PASS\n";
}
