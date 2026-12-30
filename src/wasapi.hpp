#pragma once
// Included after windows.h in main.cpp.
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <atomic>
#include <memory>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <chrono>
#include "wave.hpp"

namespace geo {
// Explicit GUIDs keep the Windows UCRT64 build independent of compiler-specific __uuidof.
inline constexpr GUID mmClass={0xBCDE0395,0xE52F,0x467C,{0x8E,0x3D,0xC4,0x57,0x92,0x91,0x69,0x2E}};
inline constexpr GUID mmIid={0xA95664D2,0x9614,0x4F35,{0xA7,0x46,0xDE,0x8D,0xB6,0x36,0x17,0xE6}};
inline constexpr GUID clientIid={0x1CB9AD4C,0xDBFA,0x4C32,{0xB1,0x78,0xC2,0xF5,0x68,0xA7,0x03,0xB2}};
inline constexpr GUID captureIid={0xC8ADBD64,0xE71E,0x48A0,{0xA4,0xDE,0x18,0x5C,0x39,0x5C,0xD3,0x17}};

inline int64_t qpc100ns() {
    LARGE_INTEGER q{},f{};QueryPerformanceCounter(&q);QueryPerformanceFrequency(&f);
    return static_cast<int64_t>(static_cast<long double>(q.QuadPart)*10000000.0L/f.QuadPart);
}
inline void checkHr(HRESULT hr,const char* operation){
    if(FAILED(hr)){char code[24];std::snprintf(code,sizeof(code),"0x%08lX",static_cast<unsigned long>(static_cast<uint32_t>(hr)));
        throw std::runtime_error(std::string(operation)+" failed ("+code+"). Check Windows audio devices and microphone permissions.");}
}
template<class T> struct ComPtr {
    T* p=nullptr;
    ComPtr()=default;ComPtr(const ComPtr&)=delete;ComPtr& operator=(const ComPtr&)=delete;
    ~ComPtr(){if(p)p->Release();}
    T* operator->()const{return p;}
    T** put(){if(p){p->Release();p=nullptr;}return &p;}
};
struct CoScope {
    HRESULT h=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    CoScope(){checkHr(h,"COM initialization");}
    ~CoScope(){CoUninitialize();}
};
struct MixFree { void operator()(WAVEFORMATEX* x)const{if(x)CoTaskMemFree(x);} };

struct Endpoint {
    bool loopback;
    std::filesystem::path file;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> capture;
    std::unique_ptr<WaveWriter> writer;
    bool started=false;
    uint64_t packetFrames=0,signalPackets=0;
    Endpoint(bool lb,std::filesystem::path path):loopback(lb),file(std::move(path)){}
    ~Endpoint(){if(started)client->Stop();}
    void init(IMMDeviceEnumerator* enumerator,int seconds) {
        checkHr(enumerator->GetDefaultAudioEndpoint(loopback?eRender:eCapture,eConsole,device.put()),
                loopback?"Default system playback endpoint":"Default microphone endpoint");
        checkHr(device->Activate(clientIid,CLSCTX_ALL,nullptr,reinterpret_cast<void**>(client.put())),"Activate WASAPI client");
        WAVEFORMATEX* raw=nullptr;checkHr(client->GetMixFormat(&raw),"Get audio mix format");
        std::unique_ptr<WAVEFORMATEX,MixFree> fmt(raw);
        if(!fmt||fmt->nSamplesPerSec<8000||fmt->nSamplesPerSec>384000||!fmt->nBlockAlign||fmt->nChannels<1||fmt->nChannels>32||fmt->cbSize>238)
            throw std::runtime_error("Unsupported Windows audio endpoint format.");
        DWORD flags=loopback?AUDCLNT_STREAMFLAGS_LOOPBACK:0;
        checkHr(client->Initialize(AUDCLNT_SHAREMODE_SHARED,flags,1000000,0,fmt.get(),nullptr),
                loopback?"Initialize system loopback":"Initialize microphone capture");
        checkHr(client->GetService(captureIid,reinterpret_cast<void**>(capture.put())),"Get audio capture service");
        size_t fmtLength=fmt->wFormatTag==WAVE_FORMAT_PCM&&fmt->cbSize==0?16:18+fmt->cbSize;
        auto data=reinterpret_cast<const uint8_t*>(fmt.get());
        std::vector<uint8_t> blob(data,data+fmtLength);
        auto silence=fmt->wFormatTag==WAVE_FORMAT_PCM&&fmt->wBitsPerSample==8?128:0;
        writer=std::make_unique<WaveWriter>(file,blob,fmt->nSamplesPerSec,fmt->nBlockAlign,
            static_cast<uint64_t>(fmt->nSamplesPerSec)*static_cast<unsigned>(seconds),static_cast<unsigned char>(silence));
    }
    void start(){checkHr(client->Start(),loopback?"Start system audio":"Start microphone");started=true;}
    void drain(int64_t origin){
        UINT32 next=0;checkHr(capture->GetNextPacketSize(&next),"Read WASAPI packet size");
        while(next){
            BYTE* buffer=nullptr;UINT32 count=0;DWORD flags=0;UINT64 devicePosition=0,clockPosition=0;
            checkHr(capture->GetBuffer(&buffer,&count,&flags,&devicePosition,&clockPosition),"Read audio packet");
            try{
                int64_t now=qpc100ns();int64_t timestamp=static_cast<int64_t>(clockPosition);
                bool valid=!(flags&AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)&&timestamp>0&&timestamp>=origin-20000000&&timestamp<=now+20000000;
                int64_t frame=static_cast<int64_t>(writer->frames());
                if(valid){
                    frame=static_cast<int64_t>(std::llround((timestamp-origin)*static_cast<long double>(writer->rate())/10000000.0L));
                    // Small device timestamp jitter must not introduce gaps every packet.
                    if(writer->frames()>0&&std::llabs(frame-static_cast<int64_t>(writer->frames()))<static_cast<int64_t>(writer->rate()/500))
                        frame=static_cast<int64_t>(writer->frames());
                }else if(writer->frames()==0){
                    frame=std::max<int64_t>(0,static_cast<int64_t>((now-origin)*static_cast<long double>(writer->rate())/10000000.0L)-count);
                }
                bool silent=(flags&AUDCLNT_BUFFERFLAGS_SILENT)!=0;
                writer->packet(frame,buffer,count,silent);packetFrames+=count;
                if(!silent&&buffer)++signalPackets;
            }catch(...){capture->ReleaseBuffer(count);throw;}
            checkHr(capture->ReleaseBuffer(count),"Release audio packet");
            checkHr(capture->GetNextPacketSize(&next),"Read next audio packet size");
        }
    }
    void finish(int64_t origin,int64_t end){
        drain(origin);
        if(started){checkHr(client->Stop(),"Stop audio endpoint");started=false;}
        auto frames=static_cast<uint64_t>(std::max<int64_t>(0,end-origin)*static_cast<long double>(writer->rate())/10000000.0L);
        writer->padTo(frames);writer->close();
    }
};

class WasapiSession {
    std::vector<std::filesystem::path> files_;
    bool system_,mic_;int seconds_;
    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool ready_=false;
    std::string error_;
    std::atomic<bool> stop_{false};
    int64_t origin_=0;
    int64_t requestedOrigin_=0;
    std::vector<uint64_t> packetCounts_;
    void work(){
        try{
            CoScope co;
            ComPtr<IMMDeviceEnumerator> enumeration;
            checkHr(CoCreateInstance(mmClass,nullptr,CLSCTX_ALL,mmIid,reinterpret_cast<void**>(enumeration.put())),"Create Windows audio enumerator");
            std::vector<std::unique_ptr<Endpoint>> endpoints;
            size_t i=0;
            if(system_)endpoints.push_back(std::make_unique<Endpoint>(true,files_.at(i++)));
            if(mic_)endpoints.push_back(std::make_unique<Endpoint>(false,files_.at(i++)));
            for(auto& e:endpoints)e->init(enumeration.p,seconds_);
            origin_=requestedOrigin_?requestedOrigin_:qpc100ns();
            for(auto& e:endpoints)e->start();
            {std::lock_guard<std::mutex> lock(mutex_);ready_=true;}cv_.notify_one();
            int64_t deadline=origin_+static_cast<int64_t>(seconds_)*10000000;
            while(!stop_.load()&&qpc100ns()<deadline){
                for(auto& e:endpoints)e->drain(origin_);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            auto end=std::min(qpc100ns(),deadline);
            for(auto& e:endpoints){e->finish(origin_,end);packetCounts_.push_back(e->packetFrames);}
        }catch(const std::exception& e){
            std::lock_guard<std::mutex> lock(mutex_);error_=e.what();ready_=true;cv_.notify_one();
        }catch(...){
            std::lock_guard<std::mutex> lock(mutex_);error_="Unknown WASAPI capture failure.";ready_=true;cv_.notify_one();
        }
    }
public:
    WasapiSession(const std::filesystem::path& stem,bool system,bool mic,int seconds)
        :system_(system),mic_(mic),seconds_(seconds){
        if(system_){auto p=stem;p+=L".system.wav";files_.push_back(p);}
        if(mic_){auto p=stem;p+=L".mic.wav";files_.push_back(p);}
    }
    WasapiSession(const WasapiSession&)=delete;WasapiSession& operator=(const WasapiSession&)=delete;
    ~WasapiSession(){stop_.store(true);if(worker_.joinable())worker_.join();for(auto& p:files_){std::error_code ec;std::filesystem::remove(p,ec);}}
    void startAsync(int64_t timelineOrigin=0){
        requestedOrigin_=timelineOrigin;
        worker_=std::thread([this]{work();});
    }
    void waitReady(){
        std::unique_lock<std::mutex> lock(mutex_);
        if(!cv_.wait_for(lock,std::chrono::seconds(15),[this]{return ready_;})){
            stop_.store(true);throw std::runtime_error("Windows audio endpoint did not initialize in time.");
        }
        if(!error_.empty())throw std::runtime_error(error_);
    }
    void start(){startAsync();waitReady();}
    void finish(){
        stop_.store(true);if(worker_.joinable())worker_.join();
        if(!error_.empty())throw std::runtime_error(error_);
    }
    int64_t origin()const{return origin_;}
    const std::vector<std::filesystem::path>& files()const{return files_;}
    const std::vector<uint64_t>& packets()const{return packetCounts_;}
};
}
