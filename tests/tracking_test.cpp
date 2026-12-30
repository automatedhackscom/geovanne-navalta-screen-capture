#include "../src/tracking_core.hpp"
#include "../src/preferences.hpp"
#include "../src/native_encode.hpp"
#include "../src/face_timeline.hpp"
#include <cassert>
#include <iostream>
int main(){
    using namespace geo::tracking;
    Options o;
    auto d=duration(o,10,15,false);assert(d.activeSlots==150&&d.wallSeconds==300&&!d.wallProgress);
    d=duration(o,10,15,true);assert(d.activeSlots==150&&d.wallSeconds==10&&d.wallProgress);
    o.durationMode=1;d=duration(o,20,15,true);assert(!d.wallProgress&&d.activeSlots==300&&d.wallSeconds==300);
    o.durationMode=2;d=duration(o,20,15,false);assert(d.wallProgress&&d.wallSeconds==20);
    o.durationMode=3;d=duration(o,20,15,true);assert(d.wallSeconds==1800&&d.activeSlots==27000);
    geo::CaptureConfig c;c.duration=d.wallSeconds;c.fps=15;auto args=geo::region::streamEncodeArgs(c,L"libx264",L"out.mp4");
    auto it=std::find(args.begin(),args.end(),L"-frames:v");assert(it!=args.end()&&*++it==L"27000");
    Gate gate;o.resumeMs=150;o.lostMs=500;
    assert(!gate.update(true,0,o));assert(!gate.update(true,100,o));assert(gate.update(true,150,o));
    assert(!gate.update(false,200,o));assert(gate.update(true,350,o));assert(!gate.update(false,1000,o));assert(!gate.update(true,1050,o));assert(gate.update(true,1200,o));
    gate.reset();assert(!gate.update(true,1500,o));assert(gate.update(true,1650,o));o.occlusion=false;
    assert(!gate.update(false,1660,o));assert(!gate.update(true,1680,o));
    auto u=unite({10,20,50,50},{100,40,10,20});assert(u.x==10&&u.y==20&&u.w==100&&u.h==50);
    auto crop=cropBounds({90,90,10,10},100,100);assert(crop.x>=0&&crop.y>=0&&crop.x+crop.w<=100&&crop.y+crop.h<=100);
    std::vector<uint32_t> pixels(64);for(unsigned i=0;i<pixels.size();i++)pixels[i]=i;
    cropFrame(pixels,8,8,{4,4,4,4});assert(pixels.front()==36&&pixels.back()==63);
    PreBuffer buffer(1000,10,4);assert(buffer.capacity()==10);
    for(int i=0;i<20;++i)buffer.add(i,{uint32_t(i)});
    geo::face::Timeline timeline;buffer.flush(20,[&](Sample& s){assert(s.slot>=10&&s.slot<=19&&s.pixels[0]==uint32_t(s.slot));timeline.accept(s.slot);});
    timeline.accept(20);assert(timeline.count()==11&&timeline.spans().size()==1);
    PreBuffer bounded(10000,60,32ull*1024*1024);assert(bounded.capacity()==3);
    PreBuffer off(0,15,4);assert(!off.capacity());
    std::vector<uint32_t> scene,last;
    scene.assign(100*100,0xff000000);assert(sceneDelta(scene,100,100,last)==0);
    scene.assign(100*100,0xffffffff);assert(sceneDelta(scene,100,100,last)==255);
    assert(sceneDelta(scene,100,100,last)==0);
    geo::Preferences pref;pref.tracking=o;pref.tracking.profileSlot=5;pref.tracking.kind=1;pref.tracking.all=true;pref.tracking.crop=true;pref.tracking.bufferMs=3000;
    assert(geo::decodePreferences(geo::encodePreferences(pref))==pref);
    auto old=geo::decodePreferences("schema=1\n");assert(old.tracking==Options{});
    auto invalid=geo::decodePreferences("schema=1\ntrack_confidence=999\ntrack_profileSlot=0\ntrack_bufferMs=-99\n");assert(invalid.tracking==Options{});
    std::cout<<"PASS tracking duration/encoder cap, confirmation/occlusion, crop, pre-buffer/timeline, scene changes, settings migration\n";
}
