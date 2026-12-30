#include "../src/stream_queue.hpp"
#include "../src/native_encode.hpp"
#include "../src/freehand.hpp"
#include <cassert>
#include <iostream>
#include <thread>
int main(){
    using namespace geo::region;
    const size_t n=1920ull*1200*4;
    auto cap=streamQueueCapacity(n);
    assert(cap>=1&&cap<=12&&cap*n<=96ull*1024*1024);
    assert(streamQueueCapacity(4)==12);
    StreamQueue q(4);assert(q.push(0,{0xFF008800}));
    for(size_t i=1;i<q.capacity();++i)assert(q.push(int(i),{uint32_t(i)}));
    assert(!q.hasRoom());assert(!q.push(int(q.capacity()),{1}));assert(q.dropped()==1);
    StreamQueue pool(16);std::vector<uint32_t> reused{1,2,3,4};auto ptr=reused.data();
    assert(pool.hasRoom());pool.recycle(std::move(reused));auto out=pool.takeBuffer();assert(out.data()==ptr&&out.size()==4);
    assert(pool.takeBuffer().empty());pool.finish();assert(!pool.hasRoom());
    q.finish();
    StreamFrame f{};int count=0;while(q.pop(f)){assert(f.slot==count++);assert(f.pixels.size()==1);}
    assert(count==int(q.capacity())&&q.highWater()==q.capacity());
    StreamQueue a(4);std::thread t([&]{StreamFrame v{};assert(!a.pop(v));});a.abort();t.join();
    geo::CaptureConfig c;c.width=102;c.height=100;c.duration=2;c.fps=15;c.maxHeight=0;c.qualityCrf=16;
    auto args=streamEncodeArgs(c,L"libx264",L"clip.mp4");
    auto has=[&](const wchar_t* x){return std::find(args.begin(),args.end(),x)!=args.end();};
    assert(has(L"pipe:0")&&has(L"-frames:v")&&has(L"-nostdin")&&has(L"zerolatency"));
    auto alpha=maskAlphaArgs(c,L"mask.pgm",L"clip.mp4",L"clip.webm");
    assert(std::find(alpha.begin(),alpha.end(),L"mask.pgm")!=alpha.end());
    std::cout<<"PASS bounded queue, exact CFR slot retention, abort, streaming arguments, alpha mask arguments\n";
}
