#include "../src/async_tracking.hpp"
#include "../src/preferences_store.hpp"
#include "../src/face_timeline.hpp"
#include <cassert>
#include <iostream>
#include <chrono>
int main(){
    using namespace geo::tracking;
    Options o;assert(presetFor(o)==2);applyPreset(o,3);assert(presetFor(o)==3);
    o.confidence=73;assert(presetFor(o)==0);applyPreset(o,1);assert(presetFor(o)==1);
    o.backend=2;o.fpsMode=2;o.queueMs=100;o.sceneDebounceMs=750;o.margin=9;o.activeSearchSec=60;o.manualCapSec=120;
    assert(captureFps(o)==60);assert(duration(o,50,60,false).wallSeconds==60);assert(duration(o,90,60,false).wallSeconds==90);
    o.durationMode=3;assert(duration(o,20,60,true).activeSlots==7200);
    geo::Preferences p;p.tracking=o;p.outputFolder="C:/Geo % = test";
    auto bytes=geo::encodePreferences(p);assert(geo::decodePreferences(bytes)==p);
    auto dir=std::filesystem::temp_directory_path()/("geo154-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto path=dir/"settings.ini";geo::writeVerifiedPreferences(path,bytes);geo::verifyPreferences(path,bytes);
    bool invalidRejected=false;try{geo::writeVerifiedPreferences(path,"schema=1\n");}catch(...){invalidRejected=true;}
    assert(invalidRejected);geo::verifyPreferences(path,bytes);
    geo::atomicWritePreferences(path,"schema=1\n");bool detected=false;try{geo::verifyPreferences(path,bytes);}catch(...){detected=true;}assert(detected);
    geo::writeVerifiedPreferences(path,bytes);std::filesystem::remove_all(dir);
    auto legacy=geo::decodePreferences("schema=1\ntrack_confidence=72\ntrack_similarity=65\ntrack_interval=33\ntrack_minSize=16\ntrack_objectScore=85\ntrack_maxSide=1280\ntrack_lostMs=500\ntrack_resumeMs=200\ntrack_smoothing=75\n");
    assert(presetFor(legacy.tracking)==3&&legacy.tracking.backend==0);
    BackendPolicy backend;backend.initialize(0,true,10,1,1);assert(!backend.enabled()&&!backend.fallbacks());
    backend.initialize(1,true,10,12,12);assert(!backend.enabled()&&backend.fallbacks()==1);
    backend.initialize(1,true,20,8,12);assert(backend.enabled());assert(!backend.observe(2157,66)&&backend.fallbacks()==1);
    backend.initialize(2,true,10,20,30);assert(backend.enabled());assert(backend.observe(90,66));assert(!backend.observe(90,66));backend.fail();assert(backend.fallbacks()==1);
    backend.initialize(2,false,10,0,0);assert(!backend.enabled()&&backend.fallbacks()==1);
    ResolutionPolicy res;int side=960;for(int i=0;i<3;++i)side=res.update(side,960,100,66,true);assert(side==880);
    for(int i=0;i<20;++i){side=res.update(side,960,10,66,true);}
    assert(side==920);assert(res.update(side,960,100,66,false)==960);
    SceneDebounce scene;assert(scene.notify(true,0,250));assert(!scene.notify(true,100,250));assert(scene.notify(true,250,250));
    assert(identityCertain(.65,.55,65,10));assert(!identityCertain(.65,.62,65,5));assert(!identityCertain(.51,.30,55,5));
    for(int fps:{15,30,60}){assert(sourceSlot(10000000,fps,1000)==fps);assert(sourceSlot(-1,fps,1000)==-1);assert(sourceSlot(9999999,fps,1000)==fps-1);}
    assert(freshSample(100,1000100,100));assert(!freshSample(100,1000101,100));
    // Producer continues while consumer is stalled; newest bounded slots survive,
    // exact frame IDs and source timestamps cannot be associated with other frames.
    CaptureQueue q(1024,15,200);assert(q.capacity()==3);
    CaptureThread pump;pump.thread=std::thread([&]{for(int i=0;i<12;++i)assert(q.push({i,int64_t(i)*666667,{uint32_t(i)}}));q.finish();});pump.join();
    assert(q.dropped()==9&&q.highwater()==3);CaptureSample sample;geo::face::Timeline t;
    for(int i=9;i<12;++i){assert(q.pop(sample));assert(sample.slot==i&&sample.pixels[0]==uint32_t(i)&&sourceSlot(sample.captured,15,100)==i);t.accept(sample.slot);}
    assert(!q.pop(sample)&&t.count()==3&&t.spans().front().first==9);assert(!q.push({12,0,{}}));
    CaptureQueue bounded(32ull*1024*1024,60,2000);assert(bounded.capacity()==3);
    CaptureQueue blocked(1024,15,100);std::thread consumer([&]{CaptureSample s;assert(!blocked.pop(s));});blocked.finish();consumer.join();
    std::cout<<"PASS verified disk settings, legacy presets, bounds, backend policy, resolution hysteresis, scene debounce, rival calibration, timestamp and independent bounded queue\n";
}
