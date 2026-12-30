#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../src/face_api.hpp"
#include <windows.h>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <cmath>

template<class T> T resolve(HMODULE dll, const char* name) {
    auto address = GetProcAddress(dll, name);
    if (!address) throw std::runtime_error(std::string("Missing export: ") + name);
    return reinterpret_cast<T>(address);
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 3) { std::cerr << "[ERROR] Expected DLL and UCRT64 runtime paths\n"; return 1; }
    HMODULE dll = nullptr;
    DLL_DIRECTORY_COOKIE cookie = nullptr;
    void* engine = nullptr;
    GeoFaceDestroy destroy = nullptr;
    int result = 1;
    try {
        cookie = AddDllDirectory(argv[2]);
        if (!cookie) throw std::runtime_error("AddDllDirectory Windows error " + std::to_string(GetLastError()));
        dll = LoadLibraryExW(argv[1], nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!dll) throw std::runtime_error("LoadLibraryExW Windows error " + std::to_string(GetLastError()));
        std::cout << "[PASS] DLL and transitive runtime dependencies loaded\n";
        auto create = resolve<GeoFaceCreate>(dll, "geo_face_create");
        destroy = resolve<GeoFaceDestroy>(dll, "geo_face_destroy");
        auto detect = resolve<GeoFaceDetect>(dll, "geo_face_detect");
        resolve<GeoFaceSelect>(dll, "geo_face_select");
        resolve<GeoFaceMatch>(dll, "geo_face_match");
        auto error = resolve<GeoFaceError>(dll, "geo_face_error");
        std::cout << "[PASS] All six C ABI exports\n";
        engine = create("face_models/face_detection_yunet_2023mar.onnx",
                        "face_models/face_recognition_sface_2021dec.onnx");
        if (!engine) throw std::runtime_error(std::string("ONNX initialization: ") + error());
        std::cout << "[PASS] YuNet and SFace initialized\n";
        std::vector<uint32_t> pixels(320 * 320, 0xff000000u);
        GeoFaceBox boxes[100]{};
        int n = detect(engine, pixels.data(), 320, 320, boxes, 100);
        if (n < 0) throw std::runtime_error(std::string("YuNet inference: ") + error());
        if (n != 0) throw std::runtime_error("Unexpected detection on blank smoke-test frame");
        std::cout << "[PASS] Blank-frame detector inference (zero faces)\n";
        auto config=resolve<GeoTrackConfigure>(dll,"geo_track_configure");
        resolve<GeoTrackSelect>(dll,"geo_track_select");
        auto objects=resolve<GeoTrackObjects>(dll,"geo_track_objects");
        auto match=resolve<GeoTrackMatch>(dll,"geo_track_match");
        auto configurePerformance=resolve<GeoTrackPerformanceConfig>(dll,"geo_track_performance_v154");
        auto warmup=resolve<GeoTrackWarmupFn>(dll,"geo_track_warmup_v154");
        auto timestampMatch=resolve<GeoTrackMatch154>(dll,"geo_track_match_v154");
        auto profile=resolve<GeoTrackProfile>(dll,"geo_track_profile");
        destroy(engine);engine=nullptr;engine=create(nullptr,nullptr);
        if(!engine)throw std::runtime_error("Model-free object engine failed.");
        GeoTrackConfig c{65,55,24,80,1,1,0,50,1,500,960};
        if(config(engine,&c)!=1)throw std::runtime_error(error());
        auto draw=[&](int x,int y,unsigned seed){
            for(int j=0;j<48;++j)for(int i=0;i<48;++i){
                unsigned v=unsigned(i/4)+13u*unsigned(j/4)+seed*997u;v=(v^(v>>16))*0x45d9f3bu;v=(v^(v>>16))*0x45d9f3bu;unsigned color=(v^(v>>16))&255u;
                pixels[(y+j)*320+x+i]=0xff000000u|(color<<16)|(((color*13+seed*61)&255)<<8)|((color*7+seed*23)&255);
            }
        };
        std::fill(pixels.begin(),pixels.end(),0xff101010u);draw(30,40,1);draw(200,170,2);
        GeoFaceBox targets[]={{30,40,48,48},{200,170,48,48}};
        if(objects(engine,pixels.data(),320,320,targets,2)!=1)throw std::runtime_error(error());
        GeoTrackResult tracked{};
        std::fill(pixels.begin(),pixels.end(),0xff101010u);draw(40,48,1);draw(205,180,2);
        if(match(engine,pixels.data(),320,320,0,&tracked)!=1||tracked.matched!=2)throw std::runtime_error(std::string("Multi-object movement: ")+error());
        std::fill(pixels.begin(),pixels.end(),0xff101010u);
        if(match(engine,pixels.data(),320,320,0,&tracked)!=1||tracked.matched!=0)throw std::runtime_error("Object loss failed.");
        draw(130,120,1);draw(40,220,2);
        if(match(engine,pixels.data(),320,320,1,&tracked)!=1||tracked.matched!=2)throw std::runtime_error(std::string("Global reacquisition: ")+error());
        int bytes=profile(engine,1,nullptr,0);if(bytes<=0||bytes>4*1024*1024)throw std::runtime_error("Invalid profile serialization.");
        std::vector<char> saved(bytes);if(profile(engine,1,saved.data(),bytes)!=bytes)throw std::runtime_error(error());
        destroy(engine);engine=nullptr;engine=create(nullptr,nullptr);
        if(!engine||config(engine,&c)!=1||profile(engine,0,saved.data(),bytes)!=1)throw std::runtime_error(std::string("Profile reload: ")+error());
        if(match(engine,pixels.data(),320,320,1,&tracked)!=1||tracked.matched!=2)throw std::runtime_error("Loaded targets could not reacquire.");
        std::cout << "[PASS] Object tracking: movement, loss, multi-target reacquisition and profile roundtrip\n";

        GeoTrackPerformance perf{0,5,15};GeoTrackWarmup warmed{};GeoTrackResult154 timed{};
        if(configurePerformance(engine,&perf)!=1||warmup(engine,&warmed)!=1||warmed.selected!=0)
            throw std::runtime_error("CPU backend initialization failed.");
        if(timestampMatch(engine,pixels.data(),320,320,1,0,&timed)!=1||timed.base.matched!=2||timed.inferenceSide!=320)
            throw std::runtime_error("Timestamped tracking failed.");
        std::cout << "[PASS] v1.5.4 ABI, CPU warmup and timestamped multi-object inference\n";
        result = 0;
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Face engine smoke test: " << e.what() << '\n';
    }
    if (engine && destroy) destroy(engine);
    if (dll) FreeLibrary(dll);
    if (cookie) RemoveDllDirectory(cookie);
    return result;
}
