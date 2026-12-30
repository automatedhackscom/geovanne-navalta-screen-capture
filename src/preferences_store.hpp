#pragma once
#include "preferences.hpp"
#include <chrono>
#ifndef _WIN32
#include <system_error>
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
namespace geo {
namespace fs=std::filesystem;
#ifdef _WIN32
// The file is replaced only after the complete UTF-8 payload reaches a temp file
// in the same directory. A failed write/replace does not truncate existing settings.
inline void atomicWritePreferences(const fs::path& dest,const std::string& data){
    if(dest.empty()||data.empty()||data.size()>256*1024)throw std::runtime_error("Invalid settings destination or data.");
    fs::create_directories(dest.parent_path());
    auto temporary=dest;temporary+=L".tmp."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
    HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create temporary settings file (Windows error "+std::to_string(GetLastError())+").");
    DWORD written=0;
    bool ok=WriteFile(file,data.data(),static_cast<DWORD>(data.size()),&written,nullptr)&&written==data.size()&&FlushFileBuffers(file);
    DWORD code=ok?ERROR_SUCCESS:GetLastError();CloseHandle(file);
    if(!ok){DeleteFileW(temporary.c_str());throw std::runtime_error("Cannot save settings (Windows error "+std::to_string(code)+").");}
    if(!MoveFileExW(temporary.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        code=GetLastError();DeleteFileW(temporary.c_str());
        throw std::runtime_error("Cannot replace settings file (Windows error "+std::to_string(code)+").");
    }
}
#else
// POSIX implementation used by the portable regression test; Windows uses
// the native CreateFileW/FlushFileBuffers/MoveFileExW implementation above.
inline void atomicWritePreferences(const fs::path& dest,const std::string& data) {
    if(dest.empty()||data.empty()||data.size()>256*1024)throw std::runtime_error("Invalid settings destination or data.");
    fs::create_directories(dest.parent_path());
    auto tmp=dest;tmp+=".tmp."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    try {
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        if(!out||!out.write(data.data(),static_cast<std::streamsize>(data.size())))throw std::runtime_error("Settings temp write failed.");
        out.flush();if(!out)throw std::runtime_error("Settings flush failed.");
        out.close();if(!out)throw std::runtime_error("Settings close failed.");
        fs::rename(tmp,dest);
    }catch(...){std::error_code ec;fs::remove(tmp,ec);throw;}
}
#endif
// Only a verified readback is reported as saved.
inline void verifyPreferences(const fs::path& dest,const std::string& expected){
    const auto actual=readPreferencesFile(dest);
    if(actual!=expected||encodePreferences(decodePreferences(actual))!=expected)
        throw std::runtime_error("Settings readback verification failed.");
}
inline void writeVerifiedPreferences(const fs::path& dest,const std::string& expected){
    if(encodePreferences(decodePreferences(expected))!=expected)
        throw std::runtime_error("Settings cannot be serialized without a value change.");
    atomicWritePreferences(dest,expected);verifyPreferences(dest,expected);
}
}
