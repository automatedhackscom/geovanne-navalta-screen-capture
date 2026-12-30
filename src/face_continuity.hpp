#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace geo::face {
// Separate persisted preference from per-session mode. Old settings default to Compact.
enum class ContinuityMode { Compact=0, Black=1, Freeze=2, Separate=3, BlackSeparate=4, FreezeSeparate=5 };
struct ContinuityOptions {
    bool enabled=false;
    int fallback=0; // 0 black, 1 freeze, 2 separate, 3 black + separate, 4 freeze + separate
    bool operator==(const ContinuityOptions&)const=default;
};
inline ContinuityMode continuityMode(ContinuityOptions o){
    if(!o.enabled)return ContinuityMode::Compact;
    return static_cast<ContinuityMode>(std::clamp(o.fallback,0,4)+1);
}
inline bool continuous(ContinuityMode mode){return mode!=ContinuityMode::Compact;}
inline bool fullVideo(ContinuityMode mode){return mode==ContinuityMode::Black||mode==ContinuityMode::Freeze||mode==ContinuityMode::BlackSeparate||mode==ContinuityMode::FreezeSeparate;}
inline bool separateAudio(ContinuityMode mode){return mode==ContinuityMode::Separate||mode==ContinuityMode::BlackSeparate||mode==ContinuityMode::FreezeSeparate;}
inline int sessionSlots(int64_t elapsed100ns,int fps,int cap){
    if(fps<=0||cap<0)throw std::runtime_error("Invalid session frame limit.");
    if(elapsed100ns<=0||!cap)return 0;
    // Ceiling includes the final partial slot, at most 1/fps extra audio padding.
    constexpr int64_t unit=10000000;
    if(elapsed100ns>=int64_t(cap)*unit/fps)return cap;
    return static_cast<int>((elapsed100ns*fps+unit-1)/unit);
}
// Only explicitly accepted source frames are forwarded (including optional pre-roll).
// Missing/unobserved slots use black or last accepted frame. A tiny slot marker is enough for absent
// frames; no full-frame allocations are queued for missing target intervals.
class FullFrameComposer {
    const bool freeze_;
    std::vector<uint32_t> fallback_;
    int next_=0;
public:
    FullFrameComposer(ContinuityMode mode,std::size_t pixels):freeze_(mode==ContinuityMode::Freeze||mode==ContinuityMode::FreezeSeparate),
        fallback_(pixels,0xff000000u){
        if(!fullVideo(mode)||!pixels)throw std::runtime_error("Invalid full timeline composer.");
    }
    int count()const{return next_;}
    template<class Emit> void fillUntil(int exclusive,Emit&& emit){
        if(exclusive<next_)throw std::runtime_error("Non-monotonic full face timeline.");
        while(next_<exclusive){emit(fallback_);++next_;}
    }
    template<class Emit> void submit(int slot,const std::vector<uint32_t>& verified,Emit&& emit){
        if(!verified.empty()&&verified.size()!=fallback_.size())throw std::runtime_error("Invalid verified face frame size.");
        fillUntil(slot,emit);
        if(verified.empty())emit(fallback_);
        else{emit(verified);if(freeze_)fallback_=verified;}
        ++next_;
    }
};
}
