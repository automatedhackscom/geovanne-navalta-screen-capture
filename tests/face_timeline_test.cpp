#include "../src/face_timeline.hpp"
#include <cassert>
#include <iostream>
#include <array>
int main(){
    using namespace geo::face;
    Timeline t;t.accept(0);t.accept(1);t.accept(5);t.accept(6);t.accept(9);
    assert(t.count()==5&&t.spans().size()==3);
    assert(t.spans()[0].first==0&&t.spans()[0].end==2);
    assert(t.spans()[1].first==5&&t.spans()[1].end==7);
    assert(t.spans()[2].first==9&&t.spans()[2].end==10);
    bool failed=false;try{t.accept(9);}catch(...){failed=true;}assert(failed);
    auto root=std::filesystem::temp_directory_path();
    auto input=root/"geo_face_test_src.wav",output=root/"geo_face_test_out.wav";
    std::vector<uint8_t> fmt={1,0,1,0,0x80,0xbb,0,0,0,0x77,1,0,2,0,16,0}; // 48k mono PCM16
    const int samplesPerSlot=3200;
    {
        geo::WaveWriter w(input,fmt,48000,2,10*samplesPerSlot);
        for(int slot=0;slot<10;++slot){
            std::vector<int16_t> samples(samplesPerSlot,static_cast<int16_t>(100+slot));
            w.packet(slot*samplesPerSlot,reinterpret_cast<uint8_t*>(samples.data()),samples.size(),false);
        }
    }
    cutWave(input,output,t,15);
    // Writer includes RIFF, fmt, fact, data. Find data and check compact values.
    std::ifstream f(output,std::ios::binary);f.seekg(12);
    unsigned char chunk[8]{};
    for(;;){f.read(reinterpret_cast<char*>(chunk),8);assert(f);uint32_t size=le32(chunk+4);
        if(!std::memcmp(chunk,"data",4)){assert(size==5*samplesPerSlot*2);break;}
        f.seekg(size+(size&1),std::ios::cur);
    }
    for(int expected:{100,101,105,106,109})for(int i=0;i<samplesPerSlot;++i){unsigned char sample[2]{};f.read(reinterpret_cast<char*>(sample),2);assert(f&&le16(sample)==expected);}
    f.close();std::filesystem::remove(input);std::filesystem::remove(output);
    std::cout<<"Face timeline + exact audio slicing PASS\n";
}
