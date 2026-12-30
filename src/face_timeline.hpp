#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <cstring>
#include "wave.hpp"
namespace geo::face {
struct Span { int first,end; }; // source frame slots, end exclusive
class Timeline {
    std::vector<Span> spans_;
    int last_=-1, count_=0;
public:
    // Mark only actually enqueued verified frames. No padding across absence.
    void accept(int slot){
        if(slot<0||slot<=last_)throw std::runtime_error("Non-monotonic face timeline.");
        if(!spans_.empty()&&spans_.back().end==slot)++spans_.back().end;
        else spans_.push_back({slot,slot+1});
        last_=slot;++count_;
    }
    int count()const{return count_;}
    const auto& spans()const{return spans_;}
};
inline Timeline fullTimeline(int slots){
    if(slots<0)throw std::runtime_error("Invalid full timeline.");
    Timeline t;for(int i=0;i<slots;++i)t.accept(i);return t;
}
inline uint64_t sampleAt(int slot,unsigned rate,int fps){
    if(slot<0||fps<=0||!rate)throw std::runtime_error("Invalid audio timeline.");
    return (uint64_t(slot)*rate+unsigned(fps)/2)/unsigned(fps);
}
inline uint32_t le32(const unsigned char* b){return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);}
inline uint16_t le16(const unsigned char* b){return uint16_t(b[0])|(uint16_t(b[1])<<8);}
inline void cutWave(const std::filesystem::path& source,const std::filesystem::path& dest,const Timeline& t,int fps){
    std::ifstream f(source,std::ios::binary);unsigned char h[12]{};
    f.read(reinterpret_cast<char*>(h),12);
    if(!f||std::memcmp(h,"RIFF",4)||std::memcmp(h+8,"WAVE",4))throw std::runtime_error("Invalid captured WAV.");
    std::vector<uint8_t> fmt;uint64_t data=0,bytes=0;
    auto size=std::filesystem::file_size(source);
    while(f){
        unsigned char ch[8]{};f.read(reinterpret_cast<char*>(ch),8);if(!f)break;
        uint32_t n=le32(ch+4);auto p=uint64_t(f.tellg());
        if(p+n>size)throw std::runtime_error("Truncated captured WAV.");
        if(!std::memcmp(ch,"fmt ",4)){if(n<16||n>256)throw std::runtime_error("Unsupported WAV fmt.");fmt.resize(n);f.read(reinterpret_cast<char*>(fmt.data()),n);}
        if(!std::memcmp(ch,"data",4)){data=p;bytes=n;break;}
        f.seekg(static_cast<std::streamoff>(p+n+(n&1)));
    }
    if(fmt.size()<16||!data||t.count()==0)throw std::runtime_error("Missing audio source or timeline.");
    unsigned rate=le32(fmt.data()+4),align=le16(fmt.data()+12);
    if(fps<=0||!rate||!align)throw std::runtime_error("Invalid WAV timing.");
    const unsigned silence=le16(fmt.data())==1&&le16(fmt.data()+14)==8?128:0;
    WaveWriter out(dest,fmt,rate,align,sampleAt(t.count(),rate,fps),static_cast<unsigned char>(silence));
    std::vector<uint8_t> block(std::max<size_t>(align,65536/align*align));
    uint64_t written=0;int acceptedSlots=0;
    for(auto s:t.spans()){
        uint64_t start=sampleAt(s.first,rate,fps),end=sampleAt(s.end,rate,fps);
        acceptedSlots+=s.end-s.first;
        uint64_t target=sampleAt(acceptedSlots,rate,fps);
        uint64_t avail=std::min({end,bytes/align,start+target-written});
        if(start<avail){
            f.clear();f.seekg(static_cast<std::streamoff>(data+start*align));
            for(auto at=start;at<avail;){
                auto n=std::min<uint64_t>(avail-at,block.size()/align);
                f.read(reinterpret_cast<char*>(block.data()),static_cast<std::streamsize>(n*align));
                if(!f)throw std::runtime_error("Audio slice read failed.");
                out.packet(static_cast<int64_t>(written),block.data(),n,false);written+=n;at+=n;
            }
        }
        if(written<target){out.padTo(target);written=target;}
    }
    out.close();
}
}
