#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace geo {
// Small streaming RIFF/WAVE writer. It never holds a recording in memory.
class WaveWriter {
    std::ofstream out;
    unsigned rate_,align_;
    uint64_t limit_,frames_=0;
    unsigned char silence_;
    std::streampos factPos{},dataSizePos{},dataPos{};
    bool closed_=false;
    void u32(uint32_t n) {
        char b[4]={char(n),char(n>>8),char(n>>16),char(n>>24)};out.write(b,4);
    }
    void tag(const char* s){out.write(s,4);}
    void zeros(uint64_t n) {
        std::vector<char> block(65536,static_cast<char>(silence_));
        while(n){auto count=std::min<uint64_t>(n,block.size());out.write(block.data(),static_cast<std::streamsize>(count));n-=count;}
        if(!out)throw std::runtime_error("Unable to write audio silence.");
    }
public:
    WaveWriter(const std::filesystem::path& file,const std::vector<uint8_t>& fmt,unsigned rate,unsigned align,
               uint64_t limit,unsigned char silence=0)
        :out(file,std::ios::binary|std::ios::trunc),rate_(rate),align_(align),limit_(limit),silence_(silence) {
        if(!out||fmt.size()<16||fmt.size()>256||!rate||!align||limit>0xffff0000ull/align)
            throw std::runtime_error("Unsupported or oversized WAV recording format.");
        tag("RIFF");u32(0);tag("WAVE");
        tag("fmt ");u32(static_cast<uint32_t>(fmt.size()));out.write(reinterpret_cast<const char*>(fmt.data()),fmt.size());
        if(fmt.size()%2)out.put(0);
        tag("fact");u32(4);factPos=out.tellp();u32(0);
        tag("data");dataSizePos=out.tellp();u32(0);dataPos=out.tellp();
        if(!out)throw std::runtime_error("Unable to write WAV header.");
    }
    WaveWriter(const WaveWriter&)=delete;WaveWriter& operator=(const WaveWriter&)=delete;
    ~WaveWriter(){try{close();}catch(...){}}
    uint64_t frames()const{return frames_;}
    unsigned rate()const{return rate_;}
    unsigned align()const{return align_;}
    void padTo(uint64_t target){
        target=std::min(target,limit_);
        if(target>frames_){zeros((target-frames_)*align_);frames_=target;}
    }
    // Timestamped packets: fill gaps and skip overlaps, keeping device clocks aligned.
    void packet(int64_t start,const uint8_t* data,uint64_t count,bool silent) {
        if(start<0){auto cut=std::min<uint64_t>(count,static_cast<uint64_t>(-(start+1))+1);if(data)data+=cut*align_;count-=cut;start=0;}
        if(!count)return;
        uint64_t pos=static_cast<uint64_t>(start);
        if(pos>=limit_)return;
        if(pos<frames_){auto cut=std::min(count,frames_-pos);if(data)data+=cut*align_;count-=cut;pos+=cut;}
        if(!count)return;
        padTo(pos);count=std::min(count,limit_-frames_);
        if(silent||!data)zeros(count*align_);
        else out.write(reinterpret_cast<const char*>(data),static_cast<std::streamsize>(count*align_));
        if(!out)throw std::runtime_error("Audio WAV write failed.");
        frames_+=count;
    }
    void close() {
        if(closed_)return;
        closed_=true;
        auto bytes=frames_*align_;
        if(bytes%2)out.put(0);
        auto end=out.tellp();
        out.seekp(4);u32(static_cast<uint32_t>(static_cast<uint64_t>(end)-8));
        out.seekp(factPos);u32(static_cast<uint32_t>(frames_));
        out.seekp(dataSizePos);u32(static_cast<uint32_t>(bytes));
        out.seekp(end);out.flush();if(!out)throw std::runtime_error("Unable to finalize WAV.");
        out.close();
    }
};
}
