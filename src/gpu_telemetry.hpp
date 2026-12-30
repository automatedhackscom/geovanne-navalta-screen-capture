#pragma once
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <thread>
#include <chrono>
#include <map>
#include <string>
#include <vector>
namespace geo::region {
// Optional performance counter sampling on its own thread, never on the
// acquisition/encoder thread. Missing counters are reported as unavailable,
// not as zero GPU use. Windows can label the same engine differently by driver.
class GpuTelemetry {
    std::atomic<bool> stop_{false};std::atomic<DWORD> encoderPid_{0};
    std::thread sampler_;std::filesystem::path file_;
    void work()noexcept{
        PDH_HQUERY q=nullptr;
        try{
            std::ofstream out(file_,std::ios::binary|std::ios::trunc);
            if(!out)return;
            PDH_HCOUNTER counter=nullptr;
            if(PdhOpenQueryW(nullptr,0,&q)!=ERROR_SUCCESS||
               PdhAddEnglishCounterW(q,L"\\GPU Engine(*)\\Utilization Percentage",0,&counter)!=ERROR_SUCCESS){
                out<<"GPU Engine counters unavailable on this Windows/driver.\n";
                if(q)PdhCloseQuery(q);return;
            }
            PdhCollectQueryData(q);
            const auto start=GetTickCount64();
            while(!stop_.load()){
                for(int i=0;i<10&&!stop_.load();++i)std::this_thread::sleep_for(std::chrono::milliseconds(100));
                if(stop_.load())break;
                if(PdhCollectQueryData(q)!=ERROR_SUCCESS){out<<"GPU counter collection unavailable.\n";continue;}
                DWORD bytes=0,count=0;
                if(PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&count,nullptr)!=PDH_MORE_DATA||!bytes||bytes>8*1024*1024){out<<"GPU counter sample unavailable.\n";continue;}
                std::vector<unsigned char> storage(bytes);
                auto* data=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(storage.data());
                if(PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&count,data)!=ERROR_SUCCESS)continue;
                const auto app=L"pid_"+std::to_wstring(GetCurrentProcessId())+L"_";
                const auto enc=L"pid_"+std::to_wstring(encoderPid_.load())+L"_";
                std::map<std::wstring,double> sums;
                for(DWORD i=0;i<count;++i){
                    if(!data[i].szName)continue;
                    auto status=data[i].FmtValue.CStatus;
                    if(status!=PDH_CSTATUS_VALID_DATA&&status!=PDH_CSTATUS_NEW_DATA)continue;
                    std::wstring name=data[i].szName;
                    const bool own=name.rfind(app,0)==0, child=encoderPid_.load()!=0&&name.rfind(enc,0)==0;
                    if(!own&&!child)continue;
                    auto pos=name.find(L"engtype_");if(pos==std::wstring::npos)continue;
                    sums[(own?L"app:":L"encoder:")+name.substr(pos+8)]+=data[i].FmtValue.doubleValue;
                }
                out<<"t_ms="<<GetTickCount64()-start;
                if(sums.empty())out<<" GPU counter instances unavailable";
                for(const auto& [name,value]:sums){out<<" ";for(auto c:name)out<<char(c<128?c:'?');out<<"="<<value;}
                out<<"\n";out.flush();
            }
            PdhCloseQuery(q);q=nullptr;
        }catch(...){if(q)PdhCloseQuery(q);}
    }
public:
    explicit GpuTelemetry(std::filesystem::path p):file_(std::move(p)){
        try{sampler_=std::thread([this]{work();});}catch(...){}
    }
    ~GpuTelemetry(){finish();}
    void setEncoderPid(DWORD pid){encoderPid_=pid;}
    void finish(){stop_=true;if(sampler_.joinable())sampler_.join();}
};
}
