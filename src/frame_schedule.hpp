#pragma once
#include <algorithm>
#include <cstdint>
namespace geo::region {
// Fixed-rate timeline, independent of encoder throughput. A gap may be idle
// DXGI, a known queue-pressure skip, a late wake, or the end deadline.
inline int reachedSlot(int64_t elapsed100ns,int fps,int total){
    if(total<=0||fps<=0||elapsed100ns<=0)return 0;
    if(elapsed100ns>=int64_t(total)*10000000/fps)return total-1;
    return std::clamp(int(elapsed100ns*fps/10000000),0,total-1);
}
struct FrameScheduleStats{
    int fresh=1,idle=0,backpressure=0,scheduler=0,deadline=0;
    int repeated()const{return idle+backpressure+scheduler+deadline;}
    int performanceGaps()const{return backpressure+scheduler+deadline;}
    int accounted()const{return fresh+repeated();}
    int advance(int next,int reached){int target=std::max(next,reached);scheduler+=target-next;return target;}
};
}
