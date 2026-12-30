#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <vector>
#include <cmath>
#include <stdexcept>
#include "face_api.hpp"
#include "tracking_performance.hpp"
namespace geo::tracking {
struct Options {
    int confidence=65,similarity=55,interval=50,lostMs=500,resumeMs=150,minSize=24,smoothing=60,maxSide=960;
    int objectScore=78,bufferMs=0,durationMode=0,kind=0,profile=0,profileSlot=1; // duration: auto/active/elapsed/manual; profile: fresh/save/load
    int backend=0,fpsMode=0,queueMs=500,sceneDebounceMs=250,margin=5,activeSearchSec=0,manualCapSec=1800;
    bool reacquire=true,multiAngle=true,occlusion=true,diagnostics=false,adaptive=true,scene=true,crop=false,all=false,multi=false;
    bool operator==(const Options&)const=default;
};
inline int captureFps(const Options& o){return o.fpsMode==2?60:o.fpsMode==1?30:15;}
inline void applyPreset(Options& o,int p){
    if(p==1){o.confidence=55;o.similarity=48;o.interval=150;o.minSize=32;o.objectScore=75;o.maxSide=640;o.lostMs=800;o.resumeMs=200;o.smoothing=40;}
    if(p==2){o.confidence=65;o.similarity=55;o.interval=50;o.minSize=24;o.objectScore=78;o.maxSide=960;o.lostMs=500;o.resumeMs=150;o.smoothing=60;}
    if(p==3){o.confidence=72;o.similarity=65;o.interval=33;o.minSize=16;o.objectScore=85;o.maxSide=1280;o.lostMs=500;o.resumeMs=200;o.smoothing=75;}
}
inline int presetFor(const Options& o){
    for(int p=1;p<=3;++p){auto copy=o;applyPreset(copy,p);if(copy==o)return p;}return 0;
}
struct Duration {int activeSlots,wallSeconds;bool wallProgress;};
inline Duration duration(const Options& o,int seconds,int fps,bool continuous){
    // Manual mode is bounded at 30 minutes to avoid RIFF/WAV overflow and runaway sessions.
    int mode=o.durationMode;
    if(mode==0)mode=continuous?2:1;
    if(mode==3)return {o.manualCapSec*fps,o.manualCapSec,true};
    if(mode==2)return {seconds*fps,seconds,true};
    return {seconds*fps,(o.activeSearchSec?std::max(seconds,o.activeSearchSec):std::max(300,seconds*5)),false};
}
class Gate {
    bool opened_=false;int64_t first_=-1,last_=-1;
public:
    void reset(){opened_=false;first_=last_=-1;}
    bool update(bool match,int64_t now,const Options& o){
        if(match){if(first_<0)first_=now;last_=now;if(now-first_>=o.resumeMs)opened_=true;return opened_;}
        first_=-1;
        // Never record unverified pixels on a miss. Preserve the confirmation state for short occlusions.
        if(last_<0||!o.occlusion||now-last_>o.lostMs)opened_=false;
        return false;
    }
};
inline GeoFaceBox unite(GeoFaceBox a,GeoFaceBox b){
    if(a.w<=0||a.h<=0)return b;
    if(b.w<=0||b.h<=0)return a;
    int x=std::min(a.x,b.x),y=std::min(a.y,b.y);
    return {x,y,std::max(a.x+a.w,b.x+b.w)-x,std::max(a.y+a.h,b.y+b.h)-y};
}
inline GeoFaceBox cropBounds(GeoFaceBox b,int w,int h){
    if(b.w<=0||b.h<=0||w<=0||h<=0)return {0,0,w,h};
    double factor=std::clamp(std::max(double(b.w)*2.5/w,double(b.h)*2.5/h),0.30,1.0);
    int cw=std::clamp(int(w*factor),1,w),ch=std::clamp(int(h*factor),1,h);
    return {std::clamp(b.x+b.w/2-cw/2,0,w-cw),std::clamp(b.y+b.h/2-ch/2,0,h-ch),cw,ch};
}
inline void cropFrame(std::vector<uint32_t>& p,int w,int h,GeoFaceBox c){
    if(c.w<=0||c.h<=0||c.x<0||c.y<0||c.x+c.w>w||c.y+c.h>h||p.size()!=size_t(w)*h)throw std::runtime_error("Invalid tracking crop");
    if(c.w==w&&c.h==h)return;
    std::vector<uint32_t> out(p.size());
    for(int y=0;y<h;++y){
        const int64_t fy=h>1?int64_t(y)*(c.h-1)*256/(h-1):0;int y0=c.y+int(fy/256),y1=std::min(y0+1,c.y+c.h-1),b=int(fy%256);
        for(int x=0;x<w;++x){
            const int64_t fx=w>1?int64_t(x)*(c.w-1)*256/(w-1):0;int x0=c.x+int(fx/256),x1=std::min(x0+1,c.x+c.w-1),a=int(fx%256);
            auto p00=p[size_t(y0)*w+x0],p10=p[size_t(y0)*w+x1],p01=p[size_t(y1)*w+x0],p11=p[size_t(y1)*w+x1];uint32_t v=0;
            for(int shift=0;shift<32;shift+=8){
                unsigned q00=(p00>>shift)&255,q10=(p10>>shift)&255,q01=(p01>>shift)&255,q11=(p11>>shift)&255;
                unsigned k=((q00*(256-a)+q10*a)*(256-b)+(q01*(256-a)+q11*a)*b+32768)/65536;
                v|=k<<shift;
            }
            out[size_t(y)*w+x]=v;
        }
    }
    p.swap(out);
}
struct Sample {int slot;std::vector<uint32_t> pixels;};
class PreBuffer {
    size_t cap_;int slots_;std::deque<Sample> q_;
public:
    PreBuffer(int ms,int fps,size_t frameBytes):cap_(frameBytes?std::min<size_t>(size_t((int64_t(ms)*fps+999)/1000),96ull*1024*1024/frameBytes):0),slots_(int(cap_)){}
    size_t capacity()const{return cap_;}
    void add(int slot,std::vector<uint32_t>&& p){
        if(!cap_)return;
        while(!q_.empty()&&(q_.size()>=cap_||slot-q_.front().slot>=slots_))q_.pop_front();
        q_.push_back({slot,std::move(p)});
    }
    template<class F>void flush(int current,F f){
        while(!q_.empty()){auto s=std::move(q_.front());q_.pop_front();if(current-s.slot<=slots_)f(s);}
    }
    void clear(){q_.clear();}
};
inline int sceneDelta(const std::vector<uint32_t>& p,int w,int h,std::vector<uint32_t>& last){
    std::vector<uint32_t> next;next.reserve(144);int sum=0;
    if(w<1||h<1||p.size()!=size_t(w)*h)return 0;
    for(int y=0;y<9;++y)for(int x=0;x<16;++x){
        uint32_t v=p[size_t((2*y+1)*h/18)*w+(2*x+1)*w/32];size_t i=next.size();next.push_back(v);
        if(last.size()==144)for(int c=0;c<24;c+=8)sum+=std::abs(int((v>>c)&255)-int((last[i]>>c)&255));
    }
    last.swap(next);return sum/(144*3);
}
}
