#pragma once
#include <windows.h>
#include <psapi.h>
#include <filesystem>
#include <vector>
#include "core.hpp"
namespace geo::region {
// The producer never writes to the OS pipe. An encoder writer thread owns it;
// termination closes the read end and unblocks a stalled WriteFile.
class StreamProcess {
    HANDLE writer_=nullptr, process_=nullptr;
    DWORD pid_=0;
public:
    StreamProcess(const std::filesystem::path& exe,const std::vector<std::wstring>& args,const std::filesystem::path& log) {
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        HANDLE reader=nullptr, output=nullptr;
        auto closeLocal=[&]{if(reader)CloseHandle(reader);if(output&&output!=INVALID_HANDLE_VALUE)CloseHandle(output);};
        if(!CreatePipe(&reader,&writer_,&sa,64*1024))throw std::runtime_error("Cannot create streaming video pipe.");
        try{
            if(!SetHandleInformation(writer_,HANDLE_FLAG_INHERIT,0))throw std::runtime_error("Cannot isolate streaming pipe.");
            output=CreateFileW(log.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(output==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot open encoder log.");
            std::vector<std::wstring> commandLine{exe.wstring()};commandLine.insert(commandLine.end(),args.begin(),args.end());
            auto cmd=geo::command(commandLine);
            STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
            si.StartupInfo.wShowWindow=SW_HIDE;si.StartupInfo.hStdInput=reader;si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=output;
            SIZE_T attrBytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&attrBytes);
            if(!attrBytes)throw std::runtime_error("Cannot size streaming process handle list.");
            std::vector<unsigned char> attributes(attrBytes);
            si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributes.data());
            if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&attrBytes))throw std::runtime_error("Cannot initialize streaming process handle list.");
            struct AttributeGuard{LPPROC_THREAD_ATTRIBUTE_LIST p;~AttributeGuard(){DeleteProcThreadAttributeList(p);}} guard{si.lpAttributeList};
            HANDLE allowed[]={reader,output};
            if(!UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,allowed,sizeof(allowed),nullptr,nullptr))
                throw std::runtime_error("Cannot restrict streaming encoder inherited handles.");
            PROCESS_INFORMATION pi{};
            if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,exe.parent_path().c_str(),&si.StartupInfo,&pi))
                throw std::runtime_error("Cannot launch streaming FFmpeg. Windows error "+std::to_string(GetLastError()));
            process_=pi.hProcess;pid_=pi.dwProcessId;CloseHandle(pi.hThread);closeLocal();
        }catch(...){closeLocal();closeInput();throw;}
    }
    ~StreamProcess(){closeInput();terminate();if(process_)CloseHandle(process_);}
    StreamProcess(const StreamProcess&)=delete;StreamProcess& operator=(const StreamProcess&)=delete;
    void writeFrame(const std::vector<uint32_t>& pixels) {
        const char* p=reinterpret_cast<const char*>(pixels.data());size_t remaining=pixels.size()*sizeof(uint32_t);
        while(remaining){
            DWORD written=0,n=static_cast<DWORD>(std::min<size_t>(remaining,1024*1024));
            if(!WriteFile(writer_,p,n,&written,nullptr)||!written)
                throw std::runtime_error("Streaming encoder closed the video pipe.");
            remaining-=written;p+=written;
        }
    }
    void closeInput(){if(writer_){CloseHandle(writer_);writer_=nullptr;}}
    bool exited()const{return WaitForSingleObject(process_,0)==WAIT_OBJECT_0;}
    void terminate(){if(process_&&!exited()){TerminateProcess(process_,2);WaitForSingleObject(process_,5000);}}
    DWORD wait(DWORD ms){return WaitForSingleObject(process_,ms);}
    DWORD code()const{DWORD code=2;GetExitCodeProcess(process_,&code);return code;}
    DWORD pid()const{return pid_;}
    std::string metrics()const{
        std::string s="Encoder PID="+std::to_string(pid_);
        PROCESS_MEMORY_COUNTERS m{};m.cb=sizeof(m);
        if(GetProcessMemoryInfo(process_,&m,sizeof(m)))s+="; working_set_mib="+std::to_string(m.WorkingSetSize/(1024.0*1024.0))+"; peak_mib="+std::to_string(m.PeakWorkingSetSize/(1024.0*1024.0));
        FILETIME c{},e{},k{},u{};
        if(GetProcessTimes(process_,&c,&e,&k,&u)){
            auto t=[](FILETIME x){return (uint64_t(x.dwHighDateTime)<<32)|x.dwLowDateTime;};
            s+="; cpu_ms="+std::to_string((t(k)+t(u))/10000);
        }
        return s;
    }
};
}
