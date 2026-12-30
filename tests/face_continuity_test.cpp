#include "../src/face_continuity.hpp"
#include "../src/face_timeline.hpp"
#include "../src/preferences.hpp"
#include "../src/face_encode.hpp"
#include <cassert>
#include <iostream>
#include <chrono>
int main(){
    using namespace geo::face;
    assert(continuityMode({})==ContinuityMode::Compact);
    assert(continuityMode({true,0})==ContinuityMode::Black);
    assert(continuityMode({true,1})==ContinuityMode::Freeze);
    assert(continuityMode({true,2})==ContinuityMode::Separate);
    assert(continuityMode({true,3})==ContinuityMode::BlackSeparate);
    assert(continuityMode({true,4})==ContinuityMode::FreezeSeparate);
    assert(separateAudio(ContinuityMode::BlackSeparate)&&separateAudio(ContinuityMode::FreezeSeparate));
    geo::Preferences p;
    for(int fallback=0;fallback<5;++fallback){
        p.faceContinuity={true,fallback};
        assert(geo::decodePreferences(geo::encodePreferences(p))==p);
    }
    assert(geo::decodePreferences("schema=1\n").faceContinuity==ContinuityOptions{});
    assert(geo::decodePreferences("schema=1\nface_continue_audio=9\nface_missing_video_mode=99\n").faceContinuity==ContinuityOptions{});
    assert(sessionSlots(0,15,150)==0);
    assert(sessionSlots(1,15,150)==1);
    assert(sessionSlots(10000000,15,150)==15);
    assert(sessionSlots(10000001,15,150)==16);
    assert(sessionSlots(300000000,15,150)==150);
    constexpr uint32_t black=0xff000000, red=0xffff0000, blue=0xff0000ff;
    for(auto mode:{ContinuityMode::Black,ContinuityMode::Freeze,ContinuityMode::BlackSeparate,ContinuityMode::FreezeSeparate}){
        FullFrameComposer composer(mode,2);
        std::vector<uint32_t> results;
        auto emit=[&](const std::vector<uint32_t>& v){assert(v.size()==2&&v[0]==v[1]);results.push_back(v[0]);};
        // initial gap, actual matched red, explicitly missing, skipped slot,
        // matched blue, trailing gap. Neither form includes an unmatched frame.
        composer.submit(2,{red,red},emit);
        composer.submit(3,{},emit);
        composer.submit(5,{blue,blue},emit);
        composer.fillUntil(8,emit);
        auto expected=(mode==ContinuityMode::Black||mode==ContinuityMode::BlackSeparate)?
            std::vector<uint32_t>{black,black,red,black,black,blue,black,black}:
            std::vector<uint32_t>{black,black,red,red,red,blue,blue,blue};
        assert(results==expected&&composer.count()==8);
        bool refused=false;try{composer.submit(7,{blue,blue},emit);}catch(...){refused=true;}assert(refused);
        FullFrameComposer empty(mode,2);int frames=0;
        empty.fillUntil(15,[&](const auto& v){assert(v[0]==black&&v[1]==black);++frames;});assert(frames==15);
    }
    auto t=fullTimeline(75);
    assert(t.count()==75&&t.spans().size()==1&&t.spans()[0].first==0&&t.spans()[0].end==75);
    // Continuous PCM has EXACT samples across every face-missing interval.
    auto dir=std::filesystem::temp_directory_path()/("geo_cont_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    auto src=dir/"input.wav",out=dir/"out.wav";
    const std::vector<uint8_t> fmt={1,0,1,0,0x80,0xbb,0,0,0,0x77,1,0,2,0,16,0};
    {
        geo::WaveWriter w(src,fmt,48000,2,75*3200);
        for(int slot=0;slot<75;++slot){std::vector<int16_t> data(3200,int16_t(slot+1));
            w.packet(slot*3200,reinterpret_cast<uint8_t*>(data.data()),data.size(),false);}
    }
    cutWave(src,out,t,15);
    std::ifstream f(out,std::ios::binary);f.seekg(12);unsigned char chunk[8]{};
    for(;;){f.read(reinterpret_cast<char*>(chunk),8);assert(f);auto size=le32(chunk+4);
        if(!std::memcmp(chunk,"data",4)){assert(size==75*3200*2);break;}f.seekg(size+(size&1),std::ios::cur);}
    for(int slot=0;slot<75;++slot)for(int i=0;i<3200;++i){
        unsigned char sample[2];f.read(reinterpret_cast<char*>(sample),2);assert(f&&le16(sample)==slot+1);
    }
    f.close();std::filesystem::remove_all(dir);
    auto a=audioOnlyArgs({L"system.wav",L"mic.wav"},75,15,128,L"audio.m4a");
    assert(std::find(a.begin(),a.end(),L"[0:a][1:a]amix=inputs=2:duration=shortest:normalize=1[a]")!=a.end());
    assert(std::find(a.begin(),a.end(),L"-vn")!=a.end());
    geo::ProbeSummary probe;probe.hasAudio=true;probe.audioCodec="aac";probe.streamCount=1;probe.audioDuration=5;probe.formatDuration=5;
    assert(validAudioOnly(probe,5));probe.audioDuration=4;assert(!validAudioOnly(probe,5));
    std::cout<<"PASS continuity options, clock cap, verified-only black/freeze filling, exact full PCM and separate audio validation\n";
}
