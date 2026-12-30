#include "../src/core.hpp"
#include "../src/wave.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <algorithm>
#include <iterator>
#include <cstring>

namespace fs=std::filesystem;
static std::vector<uint8_t> monoFormat(){
    // 16-bit signed PCM, 48000 Hz, mono, 96000 bytes/s.
    return {1,0,1,0,0x80,0xbb,0,0,0,0x77,1,0,2,0,16,0};
}
static void synth(const fs::path& p,double hz){
    geo::WaveWriter w(p,monoFormat(),48000,2,48000*11);
    std::vector<uint8_t> packet(480*2);
    for(int i=0;i<1100;i++){
        for(size_t k=0;k<480;k++){
            int64_t frame=int64_t(i)*480+k;
            int16_t sample=static_cast<int16_t>(std::sin(frame*hz*6.283185307179586/48000.0)*8000);
            packet[k*2]=static_cast<uint8_t>(sample);packet[k*2+1]=static_cast<uint8_t>(uint16_t(sample)>>8);
        }
        w.packet(int64_t(i)*480,packet.data(),480,false);
    }
    assert(w.frames()==528000);w.close();
}
static void synthFloat(const fs::path& p){
    // Windows typical WAVEFORMATEXTENSIBLE stereo IEEE_FLOAT @ 48 kHz, channel mask FL/FR.
    const std::vector<uint8_t> fmt={0xfe,0xff,2,0,0x80,0xbb,0,0,0,0xdc,5,0,8,0,32,0,22,0,32,0,
        3,0,0,0,3,0,0,0,0,0,0x10,0,0x80,0,0,0xaa,0,0x38,0x9b,0x71};
    geo::WaveWriter w(p,fmt,48000,8,48000);
    std::vector<uint8_t> packet(480*8);
    for(int i=0;i<100;i++){
        for(size_t k=0;k<480;k++){
            int64_t frame=int64_t(i)*480+k;
            float x=static_cast<float>(std::sin(frame*523.25*6.283185307179586/48000.0)*0.2);
            std::memcpy(packet.data()+k*8,&x,4);std::memcpy(packet.data()+k*8+4,&x,4);
        }
        w.packet(int64_t(i)*480,packet.data(),480,false);
    }
    w.close();
}
int main(int argc,char** argv){
    using namespace geo;
    auto dir=argc>1?fs::path(argv[1]):fs::temp_directory_path()/"geo-audio-regression";
    fs::create_directories(dir);
    auto file=dir/"gap.wav";
    {
        WaveWriter w(file,monoFormat(),48000,2,100);
        uint8_t packet[]={1,0,2,0,3,0,4,0};
        w.packet(2,packet,4,false);assert(w.frames()==6);
        w.packet(4,packet,4,false);assert(w.frames()==8);
        w.packet(-4,packet,4,false);assert(w.frames()==8);
        w.padTo(10);assert(w.frames()==10);
        w.close();
    }
    auto raw=readBinary(file);
    auto data=raw.find("data");assert(data!=std::string::npos&&raw.size()-data-8==20);
    assert(raw[data+8]==0&&raw[data+9]==0&&raw[data+12]==1);
    assert(raw[data+20]==3&&raw[data+22]==4);
    fs::remove(file);
    synth(dir/"system.wav",440);synth(dir/"mic.wav",660);synthFloat(dir/"float.wav");
    auto args=audioMuxArgs((dir/"video.mp4").wstring(),{(dir/"system.wav").wstring(),(dir/"mic.wav").wstring()},0.125,10,(dir/"mixed.mp4").wstring());
    assert(std::find(args.begin(),args.end(),L"copy")!=args.end());
    assert(std::find(args.begin(),args.end(),L"aac")!=args.end());
    auto filter=std::find(args.begin(),args.end(),L"-filter_complex");assert(filter!=args.end()&&(filter+1)->find(L"amix=inputs=2")!=std::wstring::npos);
    auto one=audioMuxArgs((dir/"video.mp4").wstring(),{(dir/"system.wav").wstring()},0,10,(dir/"system.mp4").wstring());
    assert(std::find(one.begin(),one.end(),L"[a0]")!=one.end());
    assert(wantsAudio(AudioMode::System)&&nativeAudio(AudioMode::Both)&&!nativeAudio(AudioMode::DirectShow)&&!wantsAudio(AudioMode::Silent));
    // ASCII-only validation paths for the portable FFmpeg integration test.
    auto saveArgs=[&](const char* name,const std::vector<std::wstring>& list){
        std::ofstream out(dir/name,std::ios::binary);
        for(const auto& a:list){std::string bytes(a.begin(),a.end());out.write(bytes.data(),bytes.size());out.put('\0');}
    };
    if(argc>1){saveArgs("mixed.args",args);saveArgs("system.args",one);}
    else{fs::remove(dir/"system.wav");fs::remove(dir/"mic.wav");fs::remove(dir/"float.wav");}
    std::cout<<"Audio WAV, gap/overlap repair, mode and mux-argument tests passed\n";
}
