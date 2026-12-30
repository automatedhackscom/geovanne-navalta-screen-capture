#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace geo::tracking {
// CPU (0) is a predictable baseline, Auto (1) benchmarks, OpenCL (2) requests
// acceleration but still falls back permanently if the device is unreliable.
class BackendPolicy {
    bool enabled_=false;int slow_=0, fallback_=0;
public:
    bool enabled()const{return enabled_;}
    int fallbacks()const{return fallback_;}
    void initialize(int preference,bool ready,int cpuMs,int clMs,int worstMs){
        enabled_=preference!=0&&ready&&worstMs<=120&&clMs<=120&&
            (preference==2||clMs*100<=std::max(1,cpuMs)*90);
        fallback_=(preference!=0&&!enabled_)?1:0;slow_=0;
    }
    void fail(){if(enabled_){enabled_=false;++fallback_;}slow_=0;}
    bool observe(int ms,int budget){
        if(!enabled_)return false;
        if(ms>std::max(150,budget*3)){fail();return false;}
        if(ms>std::max(40,budget)){if(++slow_>=2)fail();}else slow_=0;
        return enabled_;
    }
};
class ResolutionPolicy {
    int slow_=0,fast_=0;
public:
    int update(int current,int ceiling,int ms,int budget,bool enabled){
        if(!enabled){slow_=fast_=0;return ceiling;}
        if(ms>budget){fast_=0;if(++slow_>=3){slow_=0;return std::max(480,current-80);}}
        else if(ms*2<budget){slow_=0;if(++fast_>=20){fast_=0;return std::min(ceiling,current+40);}}
        else slow_=fast_=0;
        return current;
    }
};
class SceneDebounce {
    int64_t last_=-1;
public:
    // All suspicious samples force verification; only repeated notifications
    // within the cooldown are suppressed (never trust a stale identity).
    bool notify(bool cut,int64_t ms,int debounce){
        if(!cut)return false;
        if(last_>=0&&ms-last_<debounce)return false;
        last_=ms;return true;
    }
};
inline bool identityCertain(double best,double rival,int threshold,int margin){
    return std::isfinite(best)&&best>=threshold/100.0&&best-rival+1e-9>=margin/100.0;
}
inline int sourceSlot(int64_t ticks,int fps,int cap){
    if(ticks<0||fps<=0||cap<=0)return -1;
    return int(std::min<int64_t>(cap,ticks/10000000*fps+(ticks%10000000)*fps/10000000));
}
inline bool freshSample(int64_t captured,int64_t now,int maxAgeMs){
    return now>=captured&&now-captured<=int64_t(maxAgeMs)*10000;
}
}
