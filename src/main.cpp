#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>
#include <thread>
#include <atomic>
#include <mutex>
#include <map>
#include <chrono>
#include <memory>
#include <algorithm>
#include <cwchar>
#include <cstring>
#include <iostream>
#include <initializer_list>
#include <commdlg.h>
#include "native_region.hpp"
#include "native_encode.hpp"
#include "stream_queue.hpp"
#include "frame_schedule.hpp"
#include "stream_process.hpp"
#ifdef GEO_SAFE_STREAMING_BUILD
#include "gpu_disabled.hpp"
#else
#include "gpu_region.hpp"
#include "gpu_mf.hpp"
#endif
#include "gpu_telemetry.hpp"
#include <psapi.h>
#include "core.hpp"
#include "ffmpeg_compat.hpp"
#include "preferences.hpp"
#include "preferences_store.hpp"
#include "annotation_win.hpp"
#include "region_selector_win.hpp"
#include "wasapi.hpp"
#include "resource.h"
#include "face_win.hpp"
#include "face_timeline.hpp"
#include "face_encode.hpp"
#include "async_tracking.hpp"

namespace fs=std::filesystem;
using namespace std::chrono_literals;
constexpr wchar_t APP[]=L"Geo Instant Screen Capture";
constexpr UINT WM_PHASE=WM_APP+1, WM_DONE=WM_APP+2, WM_REGION=WM_APP+3;
constexpr int TIMER=1,SETTINGS_TIMER=2,ANNOTATION_TIMER=3,HOTKEY=1;
enum ID { SOURCE=100,REFRESH,REGION,DURATION,FPS,RESOLUTION,BITRATE,ENCODER,AUDIO,AUDIO_SCAN,AUDIO_MODE,CURSOR,
 MODE,AUTOCOPY,SIDECARS,MINIMIZE,DIR,BROWSE,START,CANCEL,COPY,OPEN,PREVIEW,FOLDER,LOG,HELP,ANN_ENABLE,ANN_HALO,ANN_HELP,QUALITY_SETTINGS,FREEHAND,FREEHAND_OPTIONS,PLAY_AUDIO };
const COLORREF BG=RGB(242,246,252), PANEL=RGB(255,255,255), TEXT=RGB(27,42,66), MUTED=RGB(83,103,130);
const COLORREF HEADER=RGB(17,30,53), ACCENT=RGB(23,105,232), BORDER=RGB(222,230,242);
struct Area { std::wstring name; RECT r{}; HWND window=nullptr; std::wstring key; };
struct Result { bool success=false,canceled=false,sourceFallback=false,enhancementCanceled=false,audioOnly=false; std::wstring message,encoder,audioNote,recordingNote; fs::path file,log,audioFile; };
// A best-effort synthetic probe while the user edits a brush mask.
struct BrushProbe {
    std::atomic<bool> stop{false},done{false};
    std::thread worker;
    std::wstring key;
    fs::path log;
    bool ok=false;
    ~BrushProbe(){stop=true;if(worker.joinable())worker.join();std::error_code ec;fs::remove(log,ec);}
};
struct Job { geo::CaptureConfig cfg; fs::path file,log,ffmpeg,ffprobe; int encoder=0; geo::AudioMode audioMode=geo::AudioMode::System; geo::quality::Options quality;
    bool nativeRegion=false,alphaWebm=false,faceMode=false;
    int faceEncodedFrames=0;
    geo::tracking::Options tracking;fs::path trackingProfile;
    geo::face::ContinuityMode faceContinuity=geo::face::ContinuityMode::Compact;
    std::unique_ptr<geo::face::Engine> faceEngine;
    uint32_t background=0;
    geo::region::Rect region{};
    std::vector<geo::region::Point> path;
    std::vector<uint8_t> brushMask;
    std::unique_ptr<BrushProbe> brushProbe;
    std::vector<uint32_t> firstFrame;
    std::unique_ptr<geo::region::GpuRegion> gpu;
    std::vector<std::wstring> streamEncoders;
    LARGE_INTEGER firstPresent{};
    int64_t firstClock=0;
    ULONGLONG releaseTick=0,firstTick=0;
};
struct Phase { std::wstring text; bool recording,processing; ULONGLONG startTick=0; };
struct ClipboardBlock { UINT format; HGLOBAL data; };
struct App {
    HWND win{},source{},duration{},fps{},resolution{},bitrate{},encoder{},audio{},audioMode{},cursor{},mode{},autoCopy{},sidecars{},minimize{},dir{},
         status{},detail{},progress{},last{},audioHint{},settingsStatus{},annEnabled{},annHalo{},qualitySettings{},start{},cancel{},copy{},open{},preview{},folder{},log{},audioScan{},playAudio{},faceSettings{};
    HFONT font{},heading{},smallFont{},section{}; HBRUSH bg{},panel{},headerBrush{}; HICON icon{};
    std::vector<Area> areas; RECT custom{}; bool hasCustom=false;
    std::thread worker; std::atomic<bool> stopped=false; bool busy=false,closing=false,phaseRecording=false,phaseProcessing=false,scanning=false,qualityDialogOpen=false,nativeActive=false;
    std::atomic<int> processingPercent{0};
    std::atomic<bool> faceFinish{false};
    std::atomic<int> faceFrames{0};
    std::atomic<int64_t> faceClock{0},faceStopClock{0};
    bool faceContinuous=false,faceHasAudio=false,latestAudioOnly=false;
    bool trackWallProgress=false,trackDiagnostics=false;int trackWallSeconds=0,trackFps=15;HWND trackOverlay{};
    std::atomic<int> trackMatched{0},trackTotal{0},trackScore{0},trackConfidence{0},trackMs{0},trackBackend{0},trackScene{0},trackCaptured{0},trackDropped{0},trackMissed{0},trackAge{0},trackQueue{0},trackSide{0},trackFallback{0},trackRival{0};
    fs::path latestAudio;
    bool faceActive=false,facePicking=false;
    int seconds=10; ULONGLONG phaseStart=0; fs::path latest,latestLog; std::wstring phase,latestEncoder;
    std::vector<HWND> settings;
    geo::Preferences preferences;
    geo::ink::WindowsAnnotations annotations;
    RECT annotationBounds{};
    std::wstring annotationWarning;
    fs::path preferencesPath;
    std::string savedPreferences;
    std::wstring sourcePreference=L"desktop",settingsErrorText;
    bool settingsReady=false,restoringSettings=false,settingsError=false;

    geo::region::WindowsRegionSelector regionSelector;
    geo::region::Outcome pendingRegionOutcome{};
    bool hasPendingRegion=false,forceCopyOnce=false;
    bool alphaWebm=false;
    uint32_t freehandBackground=0;
    std::unique_ptr<Job> armedJob;
    std::unique_ptr<geo::region::NativeGrabber> armedGrabber;
    uint64_t activeRegionSession=0,pendingRegionSession=0;
    std::mutex diagMutex;
    std::string selectorDiagLog;
    std::mutex encoderCacheMutex;
    std::wstring encoderCacheFfmpeg;
    std::map<std::wstring,bool> encoderProbeCache;
    bool nvencChecked=false,nvencAvailable=false;
} g;

std::wstring wtext(HWND h) {
    int len=GetWindowTextLengthW(h);
    std::wstring s(static_cast<size_t>(len)+1,L'\0');
    int copied=GetWindowTextW(h,s.data(),len+1);s.resize(copied>0?copied:0); return s;
}
std::wstring widen(std::string_view s) {
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(n<=0)return L"Unable to decode message.";
    std::wstring r(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),r.data(),n);return r;
}
std::string toUtf8(std::wstring_view s){
    if(s.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)throw std::runtime_error("Cannot encode the settings text as UTF-8.");
    std::string out(static_cast<size_t>(n),'\0');
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),out.data(),n,nullptr,nullptr)!=n)
        throw std::runtime_error("Cannot encode the settings text.");
    return out;
}
std::wstring fromUtf8(std::string_view s){
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(n<=0)throw std::runtime_error("Settings contain invalid UTF-8 text.");
    std::wstring out(static_cast<size_t>(n),'\0');
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),out.data(),n)!=n)
        throw std::runtime_error("Cannot decode settings text.");
    return out;
}
void txt(HWND h,const std::wstring& s){SetWindowTextW(h,s.c_str());}
void status(const std::wstring& s){txt(g.status,s);}
void error(const std::wstring& s){MessageBoxW(g.win,s.c_str(),APP,MB_OK|MB_ICONERROR);}
bool checked(HWND h){return SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;}
int selected(HWND h){return static_cast<int>(SendMessageW(h,CB_GETCURSEL,0,0));}
void setSelection(HWND h,int n){SendMessageW(h,CB_SETCURSEL,n,0);}
void comboAdd(HWND h,const std::wstring& s){SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s.c_str()));}
int number(HWND h,int min,int max,const wchar_t* label){
    auto s=wtext(h);size_t n=0;int v;
    try {v=std::stoi(s,&n);}catch(...){throw std::runtime_error("Invalid numeric setting.");}
    if(n!=s.size()||v<min||v>max)throw std::runtime_error(std::string("Out-of-range setting: ")+std::string(label,label+wcslen(label)));
    return v;
}
RECT virtualScreen(){
    RECT r{};r.left=GetSystemMetrics(SM_XVIRTUALSCREEN);r.top=GetSystemMetrics(SM_YVIRTUALSCREEN);
    r.right=r.left+GetSystemMetrics(SM_CXVIRTUALSCREEN);r.bottom=r.top+GetSystemMetrics(SM_CYVIRTUALSCREEN); return r;
}
std::wstring areaText(RECT r){return std::to_wstring(r.right-r.left)+L" × "+std::to_wstring(r.bottom-r.top)+L" @ "+std::to_wstring(r.left)+L", "+std::to_wstring(r.top);}
fs::path moduleDir(){
    std::wstring s(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,s.data(),static_cast<DWORD>(s.size()));s.resize(n);
    return fs::path(s).parent_path();
}
bool existsFile(const fs::path& p){std::error_code ec;return fs::is_regular_file(p,ec);}
fs::path tool(const wchar_t* exe,fs::path preferredDir={}) {
    auto base=moduleDir();
    std::vector<fs::path> candidates={base/exe,base/L"tools"/exe,base/L"tools"/L"bin"/exe,base.parent_path()/L"tools"/exe,base.parent_path()/L"tools"/L"bin"/exe,fs::path(L"D:\\Apps\\ffmpeg-7.1.1-essentials_build\\ffmpeg-7.1.1-essentials_build\\bin")/exe};
    // An explicit, validated dependency folder avoids duplicating the existing
    // FFmpeg installation. It is written by Reuse_FFmpeg_Dependencies.cmd.
    for(const auto& config:{base/L"tools"/L"ffmpeg-location.txt",base.parent_path()/L"tools"/L"ffmpeg-location.txt"}){
        try{
            std::ifstream f(config,std::ios::binary);std::string line;
            if(f&&std::getline(f,line)&&line.size()<=32768){
                if(!line.empty()&&line.back()=='\r')line.pop_back();
                auto dir=fs::path(fromUtf8(line));
                if(dir.is_absolute()&&existsFile(dir/L"ffmpeg.exe")&&existsFile(dir/L"ffprobe.exe"))candidates.insert(candidates.begin(),dir/exe);
            }
        }catch(...){}
    }
    if(!preferredDir.empty())candidates.insert(candidates.begin(),preferredDir/exe);
    for(auto& p:candidates)if(existsFile(p))return fs::absolute(p);
    std::wstring b(32768,L'\0');
    // Search explicit PATH, avoiding SearchPath's implicit current-directory precedence.
    DWORD needed=GetEnvironmentVariableW(L"PATH",nullptr,0);
    std::wstring path(needed?needed:0,L'\0');
    if(needed){DWORD got=GetEnvironmentVariableW(L"PATH",path.data(),needed);path.resize(got);}
    if(!path.empty()) {
        DWORD n=SearchPathW(path.c_str(),exe,nullptr,static_cast<DWORD>(b.size()),b.data(),nullptr);
        if(n>0&&n<b.size()){b.resize(n);if(existsFile(b))return fs::path(b);}
    }
    // Common MSYS2 locations used by Windows developers.
    for(auto root:{L"D:\\msys64\\ucrt64\\bin",L"C:\\msys64\\ucrt64\\bin",L"D:\\msys64\\mingw64\\bin",L"C:\\msys64\\mingw64\\bin"}){
        auto p=fs::path(root)/exe;if(existsFile(p))return p;
    }
    return {};
}
fs::path defaultDir(){
    wchar_t p[MAX_PATH]{};
    if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_MYVIDEO|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,p)))return fs::path(p)/L"GeoInstantScreenCapture";
    return moduleDir()/L"Recordings";
}
fs::path userPreferencesPath(){
    wchar_t local[MAX_PATH]{};
    if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,local)))
        return fs::path(local)/L"GeoInstantScreenCapture"/L"settings.ini";
    DWORD needed=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);
    if(needed>0&&needed<32768){
        std::wstring path(needed,L'\0');DWORD result=GetEnvironmentVariableW(L"LOCALAPPDATA",path.data(),needed);
        if(result>0&&result<needed){path.resize(result);return fs::path(path)/L"GeoInstantScreenCapture"/L"settings.ini";}
    }
    throw std::runtime_error("Windows Local AppData is unavailable.");
}
std::wstring stamp(){
    SYSTEMTIME t;GetLocalTime(&t);wchar_t b[80];
    swprintf(b,80,L"%04u-%02u-%02u_%02u-%02u-%02u_%03u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    return b;
}
void shellOpen(const fs::path& p){
    if(p.empty()){error(L"No recording is available yet.");return;}
    if(reinterpret_cast<INT_PTR>(ShellExecuteW(g.win,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)error(L"Windows could not open this path.");
}
void postPhase(const std::wstring& s,bool recording=false,bool processing=false,ULONGLONG startTick=0) {
    auto p=std::make_unique<Phase>(Phase{s,recording,processing,startTick});
    if(PostMessageW(g.win,WM_PHASE,0,reinterpret_cast<LPARAM>(p.get())))p.release();
}

struct Handles {
    HANDLE inWrite=nullptr,inRead=nullptr,out=nullptr,proc=nullptr,thread=nullptr;
    ~Handles(){for(HANDLE h:{inWrite,inRead,out,proc,thread})if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
// Record command lines separately so structured ffprobe/progress output stays clean.
thread_local const fs::path* activeRecordingLog=nullptr;
void logRun(const std::string& msg){
    if(!activeRecordingLog)return;
    try{std::ofstream out(*activeRecordingLog,std::ios::binary|std::ios::app);if(out)out<<"\n"<<msg<<"\n";}catch(...){}
}
std::string readProcessLog(const fs::path& path){
    std::ifstream in(path,std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
}
// Captures both CLI outputs to a log, keeps stdin available for graceful FFmpeg termination.
DWORD run(const fs::path& exe,const std::vector<std::wstring>& args,const fs::path& log,
          int timeoutSeconds,bool cancelable=true,int64_t* launchClock=nullptr,int progressDuration=0,const std::atomic<bool>* localStop=nullptr) {
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    Handles h;
    if(!CreatePipe(&h.inRead,&h.inWrite,&sa,0))throw std::runtime_error("Cannot create encoder input pipe.");
    if(!SetHandleInformation(h.inWrite,HANDLE_FLAG_INHERIT,0))throw std::runtime_error("Cannot configure encoder pipe.");
    h.out=CreateFileW(log.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h.out==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create encoder log file.");
    std::vector<std::wstring> full{exe.wstring()};full.insert(full.end(),args.begin(),args.end());
    auto cmd=geo::command(full);
    try{logRun("Command: "+toUtf8(cmd));}catch(...){}
    STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    si.hStdInput=h.inRead;si.hStdOutput=si.hStdError=h.out;
    PROCESS_INFORMATION pi{};
    if(launchClock) *launchClock=geo::qpc100ns();
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,exe.parent_path().c_str(),&si,&pi))
        throw std::runtime_error("Cannot launch FFmpeg (Windows error "+std::to_string(GetLastError())+").");
    h.proc=pi.hProcess;h.thread=pi.hThread;CloseHandle(h.inRead);h.inRead=nullptr;
    auto beginning=GetTickCount64();bool sent=false;ULONGLONG stoppedAt=0,lastProgress=0;
    for(;;){
        DWORD wait=WaitForSingleObject(h.proc,100);
        if(wait==WAIT_OBJECT_0)break;
        if(wait==WAIT_FAILED){TerminateProcess(h.proc,2);WaitForSingleObject(h.proc,5000);throw std::runtime_error("Failed waiting for encoder.");}
        auto now=GetTickCount64();
        if(progressDuration>0&&now-lastProgress>=250){
            lastProgress=now;
            // Read a bounded tail; do not depend on parsing localized console output.
            std::ifstream in(log,std::ios::binary|std::ios::ate);
            if(in){
                auto size=in.tellg();if(size>0){
                    const auto bytes=std::min<std::streamoff>(size,16384);
                    in.seekg(-bytes,std::ios::end);
                    std::string buffer(static_cast<size_t>(bytes),'\0');
                    if(in.read(buffer.data(),bytes)){
                        int percent=geo::quality::progressPercent(buffer,progressDuration);
                        g.processingPercent.store(std::max(g.processingPercent.load(),percent));
                    }
                }
            }
        }
        if(!sent&&((cancelable&&g.stopped.load())||(localStop&&localStop->load())||now-beginning>static_cast<ULONGLONG>(timeoutSeconds)*1000)){
            DWORD written=0;WriteFile(h.inWrite,"q\n",2,&written,nullptr);sent=true;stoppedAt=now;
        }
        if(sent&&now-stoppedAt>5000){TerminateProcess(h.proc,2);WaitForSingleObject(h.proc,5000);break;}
    }
    DWORD code=2;GetExitCodeProcess(h.proc,&code);
    // Never accept a capture that ran past our deadline, even if FFmpeg returned 0 after q.
    if(sent&&!(cancelable&&g.stopped.load()))code=124;
    logRun("Exit code: "+std::to_string(code)+"; elapsed_ms="+std::to_string(GetTickCount64()-beginning));
    return code;
}
void appendLog(const fs::path& combined,const fs::path& part,const std::wstring& heading){
    std::ofstream out(combined,std::ios::binary|std::ios::app);
    std::ifstream in(part,std::ios::binary);
    if(out&&in){out<<"\n--- ";for(auto ch:heading)out<<static_cast<char>(ch<128?ch:'?');out<<" ---\n"<<in.rdbuf();}
}
bool hasNvencRuntime(){
    std::lock_guard<std::mutex> lock(g.encoderCacheMutex);
    if(g.nvencChecked)return g.nvencAvailable;
    g.nvencChecked=true;
    HMODULE mod=LoadLibraryExW(L"nvcuda.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(mod){FreeLibrary(mod);g.nvencAvailable=true;}
    else g.nvencAvailable=false;
    return g.nvencAvailable;
}
bool verifyClip(const Job& j,const fs::path& partial) {
    if(!existsFile(j.file)||fs::file_size(j.file)<256)return false;
    bool audioRequired=geo::wantsAudio(j.audioMode);
    if(!j.ffprobe.empty()){
        DWORD code=run(j.ffprobe,{L"-v",L"error",
                L"-show_entries",L"stream=codec_name,codec_type,width,height,r_frame_rate,avg_frame_rate,pix_fmt,nb_frames,duration,bit_rate:format=duration,size",
                L"-of",L"compact=p=1:nk=0",j.file.wstring()},partial,20);
        std::ifstream in(partial,std::ios::binary);
        std::string content((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
        auto ps=geo::parseFfprobeCompact(content);
        appendLog(j.log,partial,L"ffprobe verification (H.264 / AAC / size / frames / duration)");
        {
            std::ofstream diag(j.log,std::ios::binary|std::ios::app);
            if(diag){
                diag<<"\n--- Verification summary ---\n"
                    <<"audio_required="<<(audioRequired?"true":"false")<<"\n"
                    <<"stream_count="<<ps.streamCount<<"\n"
                    <<"video_codec="<<ps.videoCodec<<" size="<<ps.width<<"x"<<ps.height
                    <<" fps="<<ps.frameRate<<" avg_fps="<<ps.averageFrameRate<<" pix_fmt="<<ps.pixelFormat<<" bitrate="<<ps.videoBitrate<<" frames="<<ps.nbFrames<<" dur="<<ps.videoDuration<<"\n"
                    <<"audio_codec="<<(ps.hasAudio?ps.audioCodec:"MISSING")<<" dur="<<ps.audioDuration<<"\n"
                    <<"container_dur="<<ps.formatDuration<<" file_bytes="<<fs::file_size(j.file)<<"\n";
            }
        }
        if(j.nativeRegion&&ps.nbFrames!=int64_t(j.cfg.duration)*j.cfg.fps)return false;
        if(geo::quality::enabled(j.quality)){
            auto [w,h]=geo::targetSize(j.cfg);
            return code==0&&geo::quality::validOutput(ps,j.cfg.duration,audioRequired,"h264",w,h,j.cfg.fps,j.cfg.chroma444);
        }
        if(j.nativeRegion){auto [w,h]=geo::targetSize(j.cfg);if(ps.width!=w||ps.height!=h||ps.nbFrames!=int64_t(j.cfg.duration)*j.cfg.fps)return false;}
        return code==0&&geo::probeMeetsExpectations(ps,j.cfg.duration,audioRequired);
    }
    std::vector<std::wstring> args={L"-hide_banner",L"-v",L"error",L"-i",j.file.wstring(),L"-map",L"0:v:0"};
    if(audioRequired){args.insert(args.end(),{L"-map",L"0:a:0"});}
    else args.insert(args.end(),{L"-frames:v",L"1"});
    args.insert(args.end(),{L"-f",L"null",L"-"});
    DWORD code=run(j.ffmpeg,args,partial,audioRequired?j.cfg.duration+45:20);
    appendLog(j.log,partial,L"FFmpeg decode verification");
    return code==0;
}
// The audio track is verified independently of video, and quiet sources are reported.
bool quietAudio(const Job& j,const fs::path& source,const fs::path& log,const std::wstring& label) {
    DWORD code=run(j.ffmpeg,{L"-hide_banner",L"-loglevel",L"info",L"-i",source.wstring(),
        L"-map",L"0:a:0",L"-vn",L"-af",L"volumedetect",L"-f",L"null",L"-"},log,45);
    std::ifstream in(log);std::string line;double peak=-100;bool found=false;
    while(std::getline(in,line)){auto p=line.find("max_volume:");if(p!=std::string::npos){
        try{peak=std::stod(line.substr(p+11));found=true;}catch(...){}
    }}
    appendLog(j.log,log,label);
    if(code!=0||!found)throw std::runtime_error("Audio signal verification failed. Open the diagnostic log.");
    return peak<=-60.0;
}
// Only called after the source MP4 is verified. It never overwrites or
// removes the source on failure/cancellation. All attempts use unique sibling paths.
void enhanceVerifiedSource(const Job& j,Result& r,const fs::path& logPart,bool nvencOk,const std::string& encoderListing){
    auto [w,h]=geo::targetSize(j.cfg);
    auto [ow,oh]=geo::quality::outputSize(w,h,j.quality);
    auto final=j.file;final.replace_extension(L".enhanced.mp4");
    auto temp=j.file;temp.replace_extension(L".enhancing.tmp.mp4");
    auto probe=j.file;probe.replace_extension(L".encoder-test.tmp.mp4");
    std::error_code ec;
    auto removeTemps=[&]{fs::remove(temp,ec);fs::remove(probe,ec);};
    auto note=[&](const std::string& msg){std::ofstream o(j.log,std::ios::app|std::ios::binary);if(o)o<<"\n--- Quality engine ---\n"<<msg<<"\n";};
    try{
        if(existsFile(final))throw std::runtime_error("Enhanced destination already exists; source kept.");
        note("Source "+std::to_string(w)+"x"+std::to_string(h)+" @ "+std::to_string(j.cfg.fps)+
             " fps; output "+std::to_string(ow)+"x"+std::to_string(oh)+
             "; source bytes="+std::to_string(fs::file_size(j.file))+"; final CRF / quality="+std::to_string(geo::quality::finalCrf(j.quality)));
        postPhase(L"Analyzing verified source...");
        // Real encode probes include selected filters and the MP4 muxer, not merely encoder name enumeration.
        for(const auto& enc:geo::quality::candidates(j.encoder,nvencOk,j.quality.codec,j.quality.chroma444)){
            if(g.stopped.load())break;
            if(!encoderListing.empty()&&!geo::compat::listed(encoderListing,toUtf8(enc))){
                note("Encoder not advertised: "+toUtf8(enc));continue;
            }
            removeTemps();
            postPhase(L"Testing enhancement encoder: "+enc);
            DWORD code=run(j.ffmpeg,geo::quality::enhanceArgs(j.quality,w,h,j.cfg.fps,enc,j.file.wstring(),probe.wstring(),true),logPart,45);
            appendLog(j.log,logPart,L"Enhancement probe "+enc);fs::remove(probe,ec);
            if(code!=0||g.stopped.load())continue;
            g.processingPercent.store(0);
            postPhase(L"Enhancing video: "+enc,false,true);
            // Bound each attempt; cancellation uses the existing graceful FFmpeg stop path.
            const int timeout=std::clamp(j.cfg.duration*30+120,180,7200);
            code=run(j.ffmpeg,geo::quality::enhanceArgs(j.quality,w,h,j.cfg.fps,enc,j.file.wstring(),temp.wstring()),logPart,timeout,true,nullptr,j.cfg.duration);
            appendLog(j.log,logPart,L"Enhancement "+enc);
            if(code!=0||g.stopped.load()||!existsFile(temp))continue;
            postPhase(L"Validating enhanced video...");
            code=run(j.ffprobe,{L"-v",L"error",L"-show_entries",
                L"stream=codec_name,codec_type,width,height,r_frame_rate,avg_frame_rate,pix_fmt,nb_frames,duration,bit_rate:format=duration,size",
                L"-of",L"compact=p=1:nk=0",temp.wstring()},logPart,30);
            std::ifstream in(logPart,std::ios::binary);
            std::string content((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
            in.close();appendLog(j.log,logPart,L"Enhanced metadata verification");
            auto enhancedProbe=geo::parseFfprobeCompact(content);
            if(code!=0||g.stopped.load()||fs::file_size(temp)<256||
                (j.faceMode&&geo::face::fullVideo(j.faceContinuity)&&
                    (enhancedProbe.nbFrames!=j.faceEncodedFrames||!geo::face::fullAudioVideoTiming(enhancedProbe,double(j.faceEncodedFrames)/j.cfg.fps)))||
                !geo::quality::validOutput(enhancedProbe,j.faceEncodedFrames?double(j.faceEncodedFrames)/j.cfg.fps:j.cfg.duration,geo::wantsAudio(j.audioMode),
                     geo::quality::expectedCodec(j.quality.codec),ow,oh,j.cfg.fps,j.quality.chroma444)){
                note("Enhanced metadata did not meet expectations.");continue;
            }
            // Full decode catches damaged packets, not just readable metadata.
            std::vector<std::wstring> decode={L"-hide_banner",L"-v",L"error",L"-xerror",L"-i",temp.wstring(),L"-map",L"0:v:0"};
            if(geo::wantsAudio(j.audioMode))decode.insert(decode.end(),{L"-map",L"0:a:0"});
            decode.insert(decode.end(),{L"-f",L"null",L"-"});
            code=run(j.ffmpeg,decode,logPart,std::clamp(j.cfg.duration*10+60,120,3600));
            appendLog(j.log,logPart,L"Enhanced full decode");
            if(code!=0||g.stopped.load())continue;
            auto finalEncoder=enc;auto successMessage=std::wstring(L"Enhanced MP4 verified and saved.");
            // Move only after validation, with no replacement of an existing destination.
            if(!MoveFileExW(temp.c_str(),final.c_str(),MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Cannot publish enhanced MP4; source kept.");
            r.file=final;r.encoder=std::move(finalEncoder);r.message=std::move(successMessage);
            g.processingPercent.store(100);
            if(!j.quality.keepOriginal){
                fs::remove(j.file,ec);
                if(ec)note("Could not delete original; both files retained.");
            }
            note("Enhanced output committed after metadata and decode validation.");
            removeTemps();return;
        }
    }catch(const std::exception& e){note(e.what());}
    removeTemps();
    // A completed source is a successful recording even when enhancement fails.
    r.sourceFallback=true;r.enhancementCanceled=g.stopped.load();
    r.message=r.enhancementCanceled?L"Enhancement canceled; verified source MP4 kept.":L"Enhancement unavailable; verified source MP4 kept. See log.";
    note(r.enhancementCanceled?"Canceled; source retained.":"All enhancement attempts failed; source retained.");
}
#include "native_worker.inl"
#include "face_worker.inl"
void recordWorker(Job j){
    auto r=std::make_unique<Result>();r->file=j.file;r->log=j.log;
    fs::path partial=j.log;partial+=L".attempt";
    auto videoOnly=j.file;videoOnly.replace_extension(L".video-only.mp4");
    auto preflightFile=j.file;preflightFile.replace_extension(L".capture-preflight.tmp.mp4");
    bool preserveVideo=false;
    // This pointer is thread-local and cleared on all normal/exception paths.
    struct LogScope{explicit LogScope(const fs::path& path){activeRecordingLog=&path;}~LogScope(){activeRecordingLog=nullptr;}} logScope(j.log);
    try {
        // Local binary interrogation; no downloads or version assumptions.
        postPhase(L"Checking FFmpeg capabilities...");
        auto code=run(j.ffmpeg,{L"-version"},partial,15);
        appendLog(j.log,partial,L"FFmpeg version");
        if(code!=0)throw std::runtime_error("FFmpeg version check failed. See diagnostic log.");
        std::string encoderListing;
        code=run(j.ffmpeg,{L"-hide_banner",L"-encoders"},partial,15);
        if(code==0)encoderListing=readProcessLog(partial);
        appendLog(j.log,partial,L"Advertised encoders");
        code=run(j.ffmpeg,{L"-hide_banner",L"-devices"},partial,15);
        auto deviceListing=readProcessLog(partial);
        appendLog(j.log,partial,L"Advertised devices");
        // Device enumeration is advisory; a failed listing must not prevent an actual probe.
        if(code==0&&!geo::compat::listed(deviceListing,"gdigrab"))logRun("gdigrab not advertised; testing actual input.");
        if(code==0&&!j.cfg.audio.empty()&&!geo::compat::listed(deviceListing,"dshow"))logRun("dshow not advertised; testing actual input.");
        if(g.stopped.load())throw std::runtime_error("Canceled.");
        bool probeHints=true;
        postPhase(L"Checking selected desktop/audio input...");
        auto inputArgs=geo::inputPreflightArgs(j.cfg,probeHints);
        if(!geo::validCaptureCommand(inputArgs,j.cfg,probeHints))throw std::runtime_error("Invalid capture input command.");
        code=run(j.ffmpeg,inputArgs,partial,25);
        auto preflightLog=readProcessLog(partial);
        appendLog(j.log,partial,L"Desktop input preflight (default FFmpeg queues)");
        if(code!=0&&!g.stopped.load()&&geo::compat::probeHintRejected(preflightLog)){
            probeHints=false;
            logRun("Optional probe hints rejected; retrying once without them.");
            inputArgs=geo::inputPreflightArgs(j.cfg,probeHints);
            if(!geo::validCaptureCommand(inputArgs,j.cfg,probeHints))throw std::runtime_error("Invalid retry command.");
            code=run(j.ffmpeg,inputArgs,partial,25);
            appendLog(j.log,partial,L"Desktop input preflight without probe hints");
        }
        if(code!=0||g.stopped.load())throw std::runtime_error("Desktop/audio input preflight failed. Encoder switching cannot repair an input error. See diagnostic log.");

        const bool nvencOk=hasNvencRuntime();
        if(!nvencOk&&(j.encoder==0||j.encoder==2)){
            std::ofstream diag(j.log,std::ios::binary|std::ios::app);
            if(diag)diag<<"\n--- Encoder capability ---\nNVENC skipped: nvcuda.dll unavailable on this system.\n";
        }
        auto encs=j.cfg.chroma444?std::vector<std::wstring>{L"libx264"}:geo::encoderCandidates(j.encoder,nvencOk);
        auto [tw,th]=geo::targetSize(j.cfg);
        for(const auto& enc:encs){
            if(g.stopped.load())break;
            if(!encoderListing.empty()&&!geo::compat::listed(encoderListing,toUtf8(enc))){
                logRun("Capture encoder not advertised: "+toUtf8(enc));continue;
            }
            const std::wstring cacheKey=enc+L"|"+std::to_wstring(tw)+L"x"+std::to_wstring(th)+L"|"+std::to_wstring(j.cfg.fps)
                +L"|"+std::to_wstring(j.cfg.kbps)+L"|"+std::to_wstring(j.cfg.qualityCrf)+L"|"+std::to_wstring(j.cfg.chroma444);
            bool cachedHit=false,cachedOk=false;
            {
                std::lock_guard<std::mutex> lock(g.encoderCacheMutex);
                if(g.encoderCacheFfmpeg!=j.ffmpeg.wstring()){
                    g.encoderCacheFfmpeg=j.ffmpeg.wstring();
                    g.encoderProbeCache.clear();
                }
                auto it=g.encoderProbeCache.find(cacheKey);
                if(it!=g.encoderProbeCache.end()){cachedHit=true;cachedOk=it->second;}
            }
            if(cachedHit&&!cachedOk){
                std::ofstream diag(j.log,std::ios::binary|std::ios::app);
                if(diag)diag<<"\n--- Probe skipped (cached unavailable): "<<std::string(enc.begin(),enc.end())<<" ---\n";
                continue;
            }
            if(!cachedHit){
                postPhase(L"Testing encoder: "+enc);
                auto probe=run(j.ffmpeg,geo::encoderProbeArgs(j.cfg,enc),partial,15);
                appendLog(j.log,partial,L"Probe "+enc+L" (pix_fmt="+geo::capturePixelFormat(j.cfg,enc)+L")");
                bool ok=(probe==0);
                {
                    std::lock_guard<std::mutex> lock(g.encoderCacheMutex);
                    if(!g.stopped.load())g.encoderProbeCache[cacheKey]=ok;
                }
                if(!ok||g.stopped.load())continue;
            }
            // Exercise the actual device, encoder, filter and MP4 muxer before
            // starting the user's full recording or the native audio session.
            auto trial=j.cfg;trial.duration=1;
            auto trialArgs=geo::captureArgs(trial,enc,preflightFile.wstring(),probeHints);
            if(!geo::validCaptureCommand(trialArgs,trial,probeHints))throw std::runtime_error("Invalid generated capture command.");
            std::error_code ec;fs::remove(preflightFile,ec);
            postPhase(L"Checking live capture encoder: "+enc);
            auto trialCode=run(j.ffmpeg,trialArgs,partial,30);
            auto trialLog=readProcessLog(partial);
            appendLog(j.log,partial,L"Actual desktop encoder preflight "+enc);
            bool trialOk=trialCode==0&&existsFile(preflightFile)&&fs::file_size(preflightFile)>256;
            if(trialOk&&!j.ffprobe.empty()&&!g.stopped.load()){
                auto probeExit=run(j.ffprobe,{L"-v",L"error",L"-show_entries",
                    L"stream=codec_name,codec_type,width,height,nb_frames,duration:format=duration",
                    L"-of",L"compact=p=1:nk=0",preflightFile.wstring()},partial,15);
                auto summary=geo::parseFfprobeCompact(readProcessLog(partial));
                appendLog(j.log,partial,L"Live encoder preflight metadata "+enc);
                trialOk=probeExit==0&&summary.hasVideo&&summary.videoCodec=="h264"&&
                    summary.width==tw&&summary.height==th&&summary.nbFrames>0&&
                    (j.cfg.audio.empty()||summary.hasAudio);
            }
            fs::remove(preflightFile,ec);
            if(g.stopped.load())break;
            if(!trialOk){
                if(geo::compat::classify(trialLog)==geo::compat::Failure::Source)throw std::runtime_error("Desktop/audio input error during capture preflight. See diagnostic log.");
                logRun("Live encoder preflight failed; trying the next encoder.");continue;
            }
            fs::remove(j.file,ec);fs::remove(videoOnly,ec);
            bool native=geo::nativeAudio(j.audioMode);
            std::unique_ptr<geo::WasapiSession> audio;
            if(native){
                postPhase(L"Initializing Windows audio endpoints...");
                audio=std::make_unique<geo::WasapiSession>(j.file,
                    j.audioMode==geo::AudioMode::System||j.audioMode==geo::AudioMode::Both,
                    j.audioMode==geo::AudioMode::Microphone||j.audioMode==geo::AudioMode::Both,j.cfg.duration+5);
                // A requested but unavailable audio endpoint is an explicit error, never silently ignored.
                audio->start();
            }
            if(g.stopped.load())break;
            r->audioNote.clear();
            int64_t launch=0;
            postPhase(L"Recording via "+enc+(native?L" + WASAPI":L""),true);
            auto recordingArgs=geo::captureArgs(j.cfg,enc,(native?videoOnly:j.file).wstring(),probeHints);
            if(!geo::validCaptureCommand(recordingArgs,j.cfg,probeHints))throw std::runtime_error("Invalid recording command.");
            auto code=run(j.ffmpeg,recordingArgs,partial,j.cfg.duration+45,true,&launch);
            auto captureLog=readProcessLog(partial);
            appendLog(j.log,partial,L"Capture "+enc);
            if(native&&code==0&&!g.stopped.load()&&existsFile(videoOnly))preserveVideo=true;
            if(audio)audio->finish();
            if(g.stopped.load())break;
            if(code!=0){
                fs::remove(j.file,ec);fs::remove(videoOnly,ec);preserveVideo=false;
                if(geo::compat::classify(captureLog)==geo::compat::Failure::Source)throw std::runtime_error("Desktop/audio input failed. Encoder switching cannot repair an input error. See diagnostic log.");
                postPhase(L"Capture failed. Trying encoder fallback...");continue;
            }
            if(native){
                postPhase(L"Mixing and encoding captured audio...");
                std::vector<std::wstring> paths;
                auto offset=std::max(0.0,(launch-audio->origin())/10000000.0);
                for(size_t i=0;i<audio->files().size();++i){
                    const auto& p=audio->files()[i];
                    auto systemFirst=j.audioMode==geo::AudioMode::System||j.audioMode==geo::AudioMode::Both;
                    std::wstring label=systemFirst&&i==0?L"System audio":L"Microphone";
                    if(!existsFile(p)){
                        throw std::runtime_error("Required WASAPI audio file is missing (audio initialization failed).");
                    }
                    if(fs::file_size(p)<=44){
                        throw std::runtime_error("Captured WASAPI audio buffer is empty.");
                    }
                    paths.push_back(p.wstring());
                    if(quietAudio(j,p,partial,label+L" level"))r->audioNote+=label+L" was silent or very quiet. ";
                }
                code=run(j.ffmpeg,geo::audioMuxArgs(videoOnly.wstring(),paths,offset,j.cfg.duration,j.file.wstring(),j.cfg.audioKbps),partial,90);
                appendLog(j.log,partial,L"WASAPI audio mux (AAC)");
                if(code!=0)throw std::runtime_error("Audio mux failed. Video-only recovery was preserved.");
            }
            if(g.stopped.load())break;
            postPhase(L"Verifying MP4 streams and audio...");
            if(verifyClip(j,partial)&&!g.stopped.load()){
                if(geo::wantsAudio(j.audioMode)&&quietAudio(j,j.file,partial,L"Final MP4 audio level"))
                    r->audioNote+=L"Final audio track is silent or very quiet. ";
                if(g.stopped.load())break;
                r->success=true;r->encoder=enc;r->message=geo::wantsAudio(j.audioMode)?L"MP4 completed with verified audio track.":L"MP4 recording completed (no audio).";
                preserveVideo=false;fs::remove(videoOnly,ec);break;
            }
            if(native)throw std::runtime_error("Final video/audio verification failed. Video-only recovery was preserved.");
            fs::remove(j.file,ec);
            postPhase(L"Encoder or capture failed. Trying fallback...");
        }
        if(r->success&&geo::quality::enabled(j.quality))enhanceVerifiedSource(j,*r,partial,nvencOk,encoderListing);
        if(g.stopped.load()&&!r->success){r->success=false;r->canceled=true;r->message=L"Recording canceled. Incomplete MP4 discarded.";preserveVideo=false;}
        else if(!r->success)r->message=L"Capture failed with all candidate encoders. Open the diagnostic log.";
    }catch(const std::exception& e){
        r->message=widen(e.what());std::ofstream diagnostic(j.log,std::ios::binary|std::ios::app);
        if(diagnostic)diagnostic<<"\n--- Recording error ---\n"<<e.what()<<"\n";
    }
    if(g.stopped.load()&&!r->success){r->success=false;r->canceled=true;r->message=L"Recording canceled.";preserveVideo=false;}
    std::error_code ec;
    fs::remove(partial,ec);
    fs::remove(preflightFile,ec);
    if(!r->success)fs::remove(j.file,ec);
    if(!preserveVideo)fs::remove(videoOnly,ec);
    else if(!r->success)r->message+=L" Video-only recovery: "+videoOnly.filename().wstring();
    if(PostMessageW(g.win,WM_DONE,0,reinterpret_cast<LPARAM>(r.get())))r.release();
}

BOOL CALLBACK enumMonitor(HMONITOR m,HDC,LPRECT r,LPARAM){
    MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(m,reinterpret_cast<MONITORINFO*>(&mi)))return TRUE;
    std::wstring n=L"Monitor ";n+=mi.szDevice;n+=L" — "+areaText(*r);
    g.areas.push_back({n,*r,nullptr,L"monitor:"+std::wstring(mi.szDevice)});return TRUE;
}
BOOL CALLBACK enumWindow(HWND w,LPARAM){
    if(w==g.win||w==g.regionSelector.hwnd()||!IsWindowVisible(w)||IsIconic(w)||GetWindowTextLengthW(w)==0)return TRUE;
    if(GetWindow(w,GW_OWNER)!=nullptr&&!(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_APPWINDOW))return TRUE;
    RECT r{},clipped{},vr=virtualScreen();if(!GetWindowRect(w,&r)||!IntersectRect(&clipped,&r,&vr)||clipped.right-clipped.left<64||clipped.bottom-clipped.top<64)return TRUE;
    auto fullTitle=wtext(w);auto t=fullTitle;if(t.size()>75)t=t.substr(0,72)+L"...";
    g.areas.push_back({L"Window: "+t,clipped,w,L"window:"+fullTitle});return TRUE;
}
void refreshSources(bool chooseCustom=false){
    HWND oldWindow=nullptr;
    int previous=selected(g.source);
    if(previous>=0&&static_cast<size_t>(previous)<g.areas.size()&&!chooseCustom)oldWindow=g.areas[previous].window;
    if(chooseCustom)g.sourcePreference=L"custom";
    bool priorRestoring=g.restoringSettings;g.restoringSettings=true;
    g.areas.clear();RECT vr=virtualScreen();g.areas.push_back({L"Entire desktop — "+areaText(vr),vr,nullptr,L"desktop"});
    EnumDisplayMonitors(nullptr,nullptr,enumMonitor,0);
    RECT visible{};
    if(g.hasCustom&&IntersectRect(&visible,&g.custom,&vr)&&EqualRect(&visible,&g.custom)&&visible.right-visible.left>=32&&visible.bottom-visible.top>=32)
        g.areas.push_back({L"Custom region — "+areaText(g.custom),g.custom,nullptr,L"custom"});
    EnumWindows(enumWindow,0);
    SendMessageW(g.source,CB_RESETCONTENT,0,0);
    int match=-1,exactWindow=-1,matches=0;
    for(size_t i=0;i<g.areas.size();++i){
        comboAdd(g.source,g.areas[i].name);
        if(g.areas[i].key==g.sourcePreference){match=static_cast<int>(i);++matches;if(oldWindow&&g.areas[i].window==oldWindow)exactWindow=match;}
    }
    // Never silently switch a saved missing/ambiguous window to the entire desktop.
    int chosen=exactWindow>=0?exactWindow:matches==1?match:-1;
    setSelection(g.source,chosen);
    g.restoringSettings=priorRestoring;
    if(chosen<0&&g.status)status(L"Ready. Choose a source or draw a region.");
}
RECT currentArea(){
    int idx=selected(g.source);if(idx<0||static_cast<size_t>(idx)>=g.areas.size())throw std::runtime_error("Choose a capture source.");
    auto a=g.areas[idx];RECT r=a.r;
    if(a.window){if(!IsWindow(a.window)||IsIconic(a.window)||!GetWindowRect(a.window,&r))throw std::runtime_error("Selected window is unavailable. Refresh the source list.");}
    RECT out{},vr=virtualScreen();
    if(!IntersectRect(&out,&r,&vr)||out.right-out.left<32||out.bottom-out.top<32)throw std::runtime_error("Invalid or outdated screen region. Refresh sources.");
    if(a.key==L"custom"&&!EqualRect(&out,&r))throw std::runtime_error("Saved region no longer fits the desktop. Select it again.");
    return out;
}

HGLOBAL makeBytes(const void* bytes,size_t size) {
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,size);if(!h)throw std::runtime_error("Clipboard allocation failed.");
    void* p=GlobalLock(h);if(!p){GlobalFree(h);throw std::runtime_error("Cannot lock clipboard memory.");}
    memcpy(p,bytes,size);GlobalUnlock(h);return h;
}
HGLOBAL fileDrop(const fs::path& file) {
    auto s=file.wstring();size_t bytes=sizeof(DROPFILES)+(s.size()+2)*sizeof(wchar_t);
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,bytes);
    if(!h)throw std::runtime_error("File clipboard allocation failed.");
    auto p=static_cast<BYTE*>(GlobalLock(h));if(!p){GlobalFree(h);throw std::runtime_error("File clipboard lock failed.");}
    auto df=reinterpret_cast<DROPFILES*>(p);df->pFiles=sizeof(DROPFILES);df->fWide=TRUE;
    memcpy(p+sizeof(DROPFILES),s.c_str(),(s.size()+1)*sizeof(wchar_t));GlobalUnlock(h);return h;
}
geo::Output outputMode(){
    int i=selected(g.mode);if(i<0)i=0;return static_cast<geo::Output>(i);
}
void copyResult(){
    if(g.latest.empty()||!existsFile(g.latest))throw std::runtime_error("No recording available to copy.");
    auto mode=g.latestAudioOnly?geo::Output::File:outputMode();
    const bool hybridFileFallback=mode==geo::Output::Hybrid&&fs::file_size(g.latest)>geo::maxClipboardBytes;
    if(hybridFileFallback)mode=geo::Output::File;
    std::vector<ClipboardBlock> blocks;blocks.reserve(3);
    auto cleanup=[&]{for(auto& b:blocks)if(b.data)GlobalFree(b.data);};
    bool opened=false;
    try {
        if(mode!=geo::Output::File) {
            auto b64=geo::base64(geo::readBinary(g.latest));
            auto raw=geo::outputText(mode,b64);auto wide=widen(raw);
            if(wide.empty())throw std::runtime_error("Cannot produce clipboard text.");
            blocks.push_back({CF_UNICODETEXT,makeBytes(wide.c_str(),(wide.size()+1)*sizeof(wchar_t))});
            if(mode==geo::Output::Html||mode==geo::Output::Hybrid) {
                auto html=geo::cfHtml(raw);UINT format=RegisterClipboardFormatW(L"HTML Format");
                if(!format)throw std::runtime_error("Cannot register HTML clipboard format.");
                blocks.push_back({format,makeBytes(html.c_str(),html.size()+1)});
            }
        }
        if(mode==geo::Output::File||mode==geo::Output::Hybrid)blocks.push_back({CF_HDROP,fileDrop(g.latest)});
        for(int attempt=0;attempt<12;++attempt){if(OpenClipboard(g.win)){opened=true;break;}Sleep(40);}
        if(!opened)throw std::runtime_error("Another application is using the clipboard. Try Copy again.");
        if(!EmptyClipboard())throw std::runtime_error("Cannot empty clipboard.");
        for(auto& b:blocks){if(!SetClipboardData(b.format,b.data))throw std::runtime_error("Clipboard rejected a format.");b.data=nullptr;}
        CloseClipboard();opened=false;cleanup();
        status(hybridFileFallback?L"Copied MP4 file only (Base64 exceeds 64 MiB source limit).":
            L"Copied to clipboard. Paste with Ctrl+V in a compatible app.");
    }catch(...){if(opened)CloseClipboard();cleanup();throw;}
}
fs::path exportSidecars(bool all){
    auto b64=geo::base64(geo::readBinary(g.latest));auto stem=g.latest;stem.replace_extension();
    auto html=stem;html+=L".html";geo::writeFile(html,geo::standaloneHtml(b64));
    if(all){
        auto p=stem;p+=L".base64.txt";geo::writeFile(p,b64);
        p=stem;p+=L".data-url.txt";geo::writeFile(p,geo::dataUrl(b64));
        p=stem;p+=L".embed.html.txt";geo::writeFile(p,geo::htmlVideo(b64));
        p=stem;p+=L".embed.js";geo::writeFile(p,geo::javascript(b64));
    }
    return html;
}
void updateAudioControls(){
    if(!g.audioMode)return;
    int mode=selected(g.audioMode);
    bool legacy=mode==static_cast<int>(geo::AudioMode::DirectShow);
    EnableWindow(g.audio,!g.busy&&!g.scanning&&legacy);EnableWindow(g.audioScan,!g.busy&&!g.scanning&&legacy);
    const wchar_t* hints[]={
        L"Captures sound playing through the default Windows speakers or headphones (WASAPI loopback).",
        L"Captures your default Windows microphone. Check microphone privacy permissions.",
        L"Records system audio and microphone simultaneously, then mixes to stereo AAC.",
        L"Choose a DirectShow device or enter its exact name; use Scan to discover devices.",
        L"Records video only. Disable this mode if your clip needs sound."
    };
    if(mode>=0&&mode<5)txt(g.audioHint,hints[mode]);
}
void updateAnnotationControls(){
    if(g.annHalo&&g.annEnabled)EnableWindow(g.annHalo,!g.busy&&checked(g.annEnabled));
}
void updateQualityControls(){
    if(!g.qualitySettings)return;
    const bool advanced=geo::quality::enabled(g.preferences.quality);
    EnableWindow(g.bitrate,!g.busy&&!advanced);
    EnableWindow(g.resolution,!g.busy&&!advanced);
    txt(g.qualitySettings,L"Video quality: "+std::wstring(geo::quality::modeLabel(g.preferences.quality.mode)));
}
void setBusy(bool b){
    g.busy=b;for(HWND h:g.settings)EnableWindow(h,!b);
    EnableWindow(g.start,!b);EnableWindow(g.cancel,b);
    bool ready=!b&&!g.latest.empty();
    for(HWND h:{g.copy,g.open,g.preview,g.folder})EnableWindow(h,ready);
    EnableWindow(g.preview,ready&&!g.latestAudioOnly);
    EnableWindow(g.playAudio,!b&&!g.latestAudio.empty()&&!g.latestAudioOnly);
    txt(g.open,g.latestAudioOnly?L"Play audio":L"Play MP4");
    if(g.faceSettings)txt(g.faceSettings,L"Face options");
    if(auto button=GetDlgItem(g.win,FREEHAND))txt(button,g.preferences.tracking.kind?L"AI Object Tracking":L"AI Face Tracking");
    EnableWindow(g.log,!b&&!g.latestLog.empty());
    updateAudioControls();updateAnnotationControls();updateQualityControls();
}
void settingsFeedback(const std::wstring& message,bool failed=false){
    g.settingsError=failed;
    if(g.settingsStatus){txt(g.settingsStatus,message);InvalidateRect(g.settingsStatus,nullptr,TRUE);}
}
void restorePreferences(){
    geo::Preferences defaults;defaults.outputFolder=toUtf8(wtext(g.dir));
    auto p=defaults;bool loaded=false,failed=false;std::wstring failure;
    try{
        g.preferencesPath=userPreferencesPath();
        std::error_code ec;bool exists=fs::exists(g.preferencesPath,ec);
        if(ec)throw std::runtime_error("Cannot check the settings file: "+ec.message());
        if(exists){
            auto value=geo::decodePreferences(geo::readPreferencesFile(g.preferencesPath),defaults);
            // Validate UTF-8 before applying any values or setting a new baseline.
            (void)fromUtf8(value.outputFolder);(void)fromUtf8(value.sourceKey);(void)fromUtf8(value.audioDevice);
            p=value;loaded=true;
        }
    }catch(const std::exception& e){failed=true;failure=widen(e.what());}
    g.restoringSettings=true;
    g.preferences=p;g.sourcePreference=fromUtf8(p.sourceKey);g.hasCustom=p.hasCustom;
    g.alphaWebm=p.freehandAlpha;g.freehandBackground=p.freehandBackground;
    g.custom={p.left,p.top,p.right,p.bottom};
    txt(g.dir,fromUtf8(p.outputFolder));txt(g.duration,std::to_wstring(p.duration));txt(g.bitrate,std::to_wstring(p.bitrate));
    setSelection(g.fps,p.fpsIndex);setSelection(g.resolution,p.resolutionIndex);setSelection(g.encoder,p.encoderIndex);
    setSelection(g.audioMode,p.audioMode);setSelection(g.mode,p.clipboardMode);
    auto setCheck=[](HWND h,bool on){SendMessageW(h,BM_SETCHECK,on?BST_CHECKED:BST_UNCHECKED,0);};
    setCheck(g.cursor,p.cursor);setCheck(g.autoCopy,p.autoCopy);setCheck(g.sidecars,p.sidecars);setCheck(g.minimize,p.minimize);
    setCheck(g.annEnabled,p.annotation.enabled);setCheck(g.annHalo,p.annotation.halo);
    if(!p.audioDevice.empty()){
        auto name=fromUtf8(p.audioDevice);comboAdd(g.audio,name);setSelection(g.audio,1);
    }
    refreshSources(false);
    g.savedPreferences=loaded||failed?geo::encodePreferences(p):std::string{};
    g.restoringSettings=false;g.settingsReady=true;
    updateAudioControls();
    if(failed){
        g.settingsErrorText=failure;
        settingsFeedback(L"Settings load failed",true);
        status(L"Settings could not be loaded. Defaults are active; see Format help for settings path.");
    }else{
        settingsFeedback(loaded?L"Settings restored":L"Settings auto-save enabled");
        if(selected(g.source)>=0)status(loaded?L"Ready. Your saved settings were restored.":L"Ready. Choose Rectangle or AI Face Tracking.");
    }
}
geo::Preferences snapshotPreferences(){
    // Invalid or temporarily blank edit fields must not erase the last valid values.
    auto p=g.preferences;
    auto dir=toUtf8(wtext(g.dir));
    if(!dir.empty()&&geo::validPrefText(dir,128*1024))p.outputFolder=dir;
    auto source=toUtf8(g.sourcePreference);
    if(!source.empty()&&geo::validPrefText(source,16384))p.sourceKey=source;
    auto device=toUtf8(wtext(g.audio));
    if(device=="Select or type a device")device.clear();
    if(geo::validPrefText(device,16384))p.audioDevice=device;
    p.duration=geo::prefInt(toUtf8(wtext(g.duration)),p.duration,10,300);
    p.bitrate=geo::prefInt(toUtf8(wtext(g.bitrate)),p.bitrate,200,15000);
    auto index=[](HWND h,int old,int max){int i=selected(h);return i>=0&&i<=max?i:old;};
    p.fpsIndex=index(g.fps,p.fpsIndex,3);p.resolutionIndex=index(g.resolution,p.resolutionIndex,3);
    p.encoderIndex=index(g.encoder,p.encoderIndex,4);p.audioMode=index(g.audioMode,p.audioMode,4);
    p.clipboardMode=index(g.mode,p.clipboardMode,5);
    p.cursor=checked(g.cursor);p.autoCopy=checked(g.autoCopy);p.sidecars=checked(g.sidecars);p.minimize=checked(g.minimize);
    p.annotation.enabled=checked(g.annEnabled);p.annotation.halo=checked(g.annHalo);
    p.freehandAlpha=g.alphaWebm;p.freehandBackground=g.freehandBackground;
    p.hasCustom=g.hasCustom&&geo::validRegion(g.custom.left,g.custom.top,g.custom.right,g.custom.bottom);
    if(p.hasCustom){p.left=g.custom.left;p.top=g.custom.top;p.right=g.custom.right;p.bottom=g.custom.bottom;}
    return p;
}
bool persistPreferences(bool forceVerify=false){
    if(!g.settingsReady||g.restoringSettings)return true;
    KillTimer(g.win,SETTINGS_TIMER);
    try{
        auto p=snapshotPreferences();auto bytes=geo::encodePreferences(p);
        g.preferences=p;
        if(bytes==g.savedPreferences&&!forceVerify){
            // No change: don't rewrite a damaged file merely because the app closes.
            if(g.settingsErrorText.empty())settingsFeedback(L"Settings unchanged");
            else settingsFeedback(L"Settings unchanged (error)",true);
            return true;
        }
        if(g.preferencesPath.empty())g.preferencesPath=userPreferencesPath();
        if(forceVerify&&bytes==g.savedPreferences){
            try{geo::verifyPreferences(g.preferencesPath,bytes);}
            catch(...){geo::writeVerifiedPreferences(g.preferencesPath,bytes);}
        }else geo::writeVerifiedPreferences(g.preferencesPath,bytes);
        g.savedPreferences=std::move(bytes);g.settingsErrorText.clear();settingsFeedback(L"Settings saved (verified)");
        return true;
    }catch(const std::exception& e){
        g.settingsErrorText=widen(e.what());settingsFeedback(L"Settings NOT saved",true);return false;
    }
}
void schedulePreferences(bool immediate=false){
    if(!g.settingsReady||g.restoringSettings)return;
    if(immediate){persistPreferences();return;}
    settingsFeedback(L"Saving settings...");
    if(!SetTimer(g.win,SETTINGS_TIMER,250,nullptr))persistPreferences();
}
void preferenceCommand(int id,int notification){
    if(!g.settingsReady||g.restoringSettings)return;
    switch(id){
        case SOURCE:
            if(notification==CBN_SELCHANGE){
                int i=selected(g.source);if(i>=0&&static_cast<size_t>(i)<g.areas.size()){
                    g.sourcePreference=g.areas[i].key;schedulePreferences(true);
                }
            }break;
        case FPS:case RESOLUTION:case ENCODER:case AUDIO_MODE:case MODE:
            if(notification==CBN_SELCHANGE)schedulePreferences(true);
            break;
        case AUDIO:
            if(notification==CBN_SELCHANGE||notification==CBN_SELENDOK||notification==CBN_KILLFOCUS)schedulePreferences(true);
            else if(notification==CBN_EDITCHANGE)schedulePreferences();
            break;
        case DIR:case DURATION:case BITRATE:
            if(notification==EN_CHANGE)schedulePreferences();
            else if(notification==EN_KILLFOCUS)schedulePreferences(true);
            break;
        case CURSOR:case AUTOCOPY:case SIDECARS:case MINIMIZE:case ANN_ENABLE:case ANN_HALO:
            if(notification==BN_CLICKED)schedulePreferences(true);
            break;
    }
}
void stopAnnotations(){
    KillTimer(g.win,ANNOTATION_TIMER);g.annotations.stop();
}
void annotationFailure(const std::wstring& explanation){
    stopAnnotations();g.annotationWarning=explanation;
    if(g.busy)status(L"Recording continues; annotation tools unavailable.");
}
void beginAnnotations(){
    if(g.stopped.load()||!g.preferences.annotation.enabled||g.annotations.active())return;
    try{
        g.annotations.start(g.win,g.annotationBounds,g.preferences.annotation,g.font,[](const geo::ink::Options& selected){
            g.preferences.annotation=selected;
            SendMessageW(g.annHalo,BM_SETCHECK,selected.halo?BST_CHECKED:BST_UNCHECKED,0);
            schedulePreferences(true);
        });
        if(g.annotations.active()&&!SetTimer(g.win,ANNOTATION_TIMER,20,nullptr))
            throw std::runtime_error("Cannot start annotation update timer.");
        if(g.annotations.active()&&g.annotations.registeredCount()<11)
            txt(g.detail,L"Some annotation shortcuts are unavailable; use the floating toolbar.");
    }catch(const std::exception& e){annotationFailure(widen(e.what()));}
}
void annotationHelp(){
    MessageBoxW(g.win,
        L"Enable Annotation tools before recording. The floating toolbar offers Mouse, Pen, Arrow, Box, Ellipse, Marker, Undo, Clear, color, width, cursor halo and click rings.\n\n"
        L"Mouse mode passes clicks through to the website. Select a tool to draw by dragging. Right-click on the canvas or choose Mouse to return to normal interaction; existing marks remain.\n\n"
        L"Recording-only shortcuts:\n"
        L"Ctrl+Shift+1 / 2 / 3 / 4 / 5: Pen / Arrow / Box / Ellipse / Marker\n"
        L"Ctrl+Shift+D: toggle drawing mode\nCtrl+Shift+M: normal mouse\n"
        L"Ctrl+Shift+H: cursor highlight\nCtrl+Shift+Z: undo\nCtrl+Shift+X: clear\nCtrl+Shift+T: show/hide toolbar\n"
        L"Ctrl+Shift+R: cancel recording\n\n"
        L"The toolbar may be visible in the captured MP4. Hide it with Ctrl+Shift+T if desired. Annotations are local desktop overlays and are intended to appear in the screen recording.",APP,MB_OK|MB_ICONINFORMATION);
}
Job prepareJob(RECT area){
        Job j;j.ffmpeg=tool(L"ffmpeg.exe");
        if(j.ffmpeg.empty())throw std::runtime_error("FFmpeg not found. Run Reuse_FFmpeg_Dependencies.cmd or place FFmpeg and FFprobe in tools.");
        j.ffprobe=tool(L"ffprobe.exe",j.ffmpeg.parent_path());
        auto r=area;
        j.cfg.x=r.left;j.cfg.y=r.top;j.cfg.width=r.right-r.left;j.cfg.height=r.bottom-r.top;
        j.cfg.duration=number(g.duration,10,300,L"duration");
        auto fps=selected(g.fps);j.cfg.fps=std::vector<int>{15,24,30,60}.at(fps);
        auto rez=selected(g.resolution);j.cfg.maxHeight=std::vector<int>{480,720,1080,0}.at(rez);
        j.quality=geo::quality::normalized(g.preferences.quality);
        j.cfg.kbps=geo::quality::enabled(j.quality)?g.preferences.bitrate:number(g.bitrate,200,15000,L"bitrate");
        j.cfg.cursor=checked(g.cursor);
        geo::quality::configureSource(j.cfg,j.quality);
        if(geo::quality::enabled(j.quality)&&j.ffprobe.empty())
            throw std::runtime_error("Quality modes require FFprobe for validation. Put ffprobe.exe beside FFmpeg, or select Original mode.");
        int audioSelection=selected(g.audioMode);
        if(audioSelection<0||audioSelection>4)throw std::runtime_error("Choose a valid audio mode.");
        j.audioMode=static_cast<geo::AudioMode>(audioSelection);
        if(j.audioMode==geo::AudioMode::DirectShow){
            j.cfg.audio=wtext(g.audio);
            if(j.cfg.audio.empty()||j.cfg.audio==L"Select or type a device")throw std::runtime_error("Select a DirectShow audio device first.");
        }
        if(geo::wantsAudio(j.audioMode)&&j.ffprobe.empty())throw std::runtime_error("FFprobe is required to verify recordings with audio. Place ffprobe.exe beside ffmpeg.exe.");
        j.encoder=selected(g.encoder);
        auto directory=fs::path(wtext(g.dir));if(directory.empty())throw std::runtime_error("Choose a recording output folder.");
        fs::create_directories(directory);
        directory=fs::absolute(directory);
        if(wtext(g.dir)!=directory.wstring()){txt(g.dir,directory.wstring());persistPreferences();}
        auto name=L"GeoCapture_"+stamp()+L"_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(GetTickCount64());j.file=directory/(name+L".mp4");j.log=directory/(name+L".log");
    return j;
}
void launchJob(Job j){
        g.seconds=j.cfg.duration;g.stopped=false;g.phaseRecording=false;g.phaseProcessing=false;g.processingPercent.store(0);g.phase=L"Preparing capture...";
        SendMessageW(g.progress,PBM_SETPOS,0,0);txt(g.detail,L"Initializing recording");
        g.nativeActive=j.nativeRegion;g.faceActive=j.faceMode;g.faceFinish=false;g.faceFrames=0;g.faceClock=0;g.faceStopClock=0;
        g.faceContinuous=j.faceMode&&geo::face::continuous(j.faceContinuity);
        g.faceHasAudio=j.faceMode&&geo::nativeAudio(j.audioMode);
        auto durationPolicy=geo::tracking::duration(j.tracking,j.cfg.duration,j.cfg.fps,g.faceContinuous);
        g.trackWallProgress=durationPolicy.wallProgress;g.trackWallSeconds=durationPolicy.wallSeconds;g.trackDiagnostics=j.faceMode&&j.tracking.diagnostics;
        g.trackMatched=0;g.trackTotal=0;g.trackScore=0;g.trackConfidence=0;g.trackMs=0;g.trackBackend=0;g.trackScene=0;g.trackCaptured=0;g.trackDropped=0;g.trackMissed=0;g.trackAge=0;g.trackQueue=0;g.trackSide=0;g.trackFallback=0;g.trackRival=0;g.trackFps=j.cfg.fps;
        setBusy(true);
        txt(g.cancel,j.faceMode?L"Stop & Save":L"Cancel");status(g.phase);SetTimer(g.win,TIMER,100,nullptr);
        g.annotationBounds={j.region.left,j.region.top,j.region.right,j.region.bottom};
        if(!j.nativeRegion)g.annotationBounds={j.cfg.x,j.cfg.y,j.cfg.x+j.cfg.width,j.cfg.y+j.cfg.height};
        g.annotationWarning.clear();
        if(j.faceMode||checked(g.minimize))ShowWindow(g.win,SW_MINIMIZE);
        if(j.faceMode&&j.tracking.diagnostics){
            RECT screen=virtualScreen();int x=screen.left+8,y=screen.top+8;constexpr int ow=420,oh=86;
            // Never knowingly place diagnostics inside capture. Exclusion is also requested on Windows 10 2004+.
            if(j.region.top-screen.top>=oh+8||screen.right-j.region.right>=ow+8||j.region.left-screen.left>=ow+8||screen.bottom-j.region.bottom>=oh+8){
                if(j.region.top-screen.top>=oh+8){}
                else if(screen.right-j.region.right>=ow+8)x=j.region.right+4;
                else if(j.region.left-screen.left>=ow+8){}
                else y=j.region.bottom+4;
                g.trackOverlay=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"Tracking diagnostics",WS_POPUP|WS_BORDER|SS_CENTER,x,y,ow,oh,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
                if(g.trackOverlay){SendMessageW(g.trackOverlay,WM_SETFONT,reinterpret_cast<WPARAM>(g.font),TRUE);SetWindowDisplayAffinity(g.trackOverlay,0x11);ShowWindow(g.trackOverlay,SW_SHOWNOACTIVATE);}
            }
        }
        auto worker=j.faceMode?recordFaceRegion:(j.nativeRegion?recordNativeRegion:recordWorker);
        try{g.worker=std::thread(worker,std::move(j));}catch(...){if(g.trackOverlay){DestroyWindow(g.trackOverlay);g.trackOverlay=nullptr;}g.nativeActive=false;g.faceActive=false;txt(g.cancel,L"Cancel");KillTimer(g.win,TIMER);setBusy(false);ShowWindow(g.win,SW_RESTORE);throw;}
}
void armNativeFrame(Job& j,geo::region::NativeGrabber& grabber,geo::region::Outcome& outcome){
    j.nativeRegion=true;j.region=outcome.rect;j.path=outcome.path;j.brushMask=std::move(outcome.brushMask);j.releaseTick=outcome.releaseTick;
    // The physical rectangle stays untouched; only the encoded canvas receives an even black pad.
    j.cfg.x=j.region.left;j.cfg.y=j.region.top;
    j.cfg.width=geo::region::evenPad(j.region.width());j.cfg.height=geo::region::evenPad(j.region.height());
    // Mask is applied before writing the first frame; capture it immediately after DWM hides overlay.
    QueryPerformanceCounter(&j.firstPresent);
    grabber.grab(j.region,j.cfg.cursor,{},j.background,j.firstFrame);
    j.firstClock=geo::qpc100ns();j.firstTick=GetTickCount64();
}
void selectRegion(bool faceMode=false);
void startRecording(){
    if(g.busy||g.scanning||g.qualityDialogOpen||g.regionSelector.active()||g.hasPendingRegion||g.facePicking)return;
    persistPreferences();
    try{
        Job j=prepareJob(currentArea());
        int idx=selected(g.source);
        if(idx>=0&&g.areas.at(size_t(idx)).key==L"custom"){
            armStreaming(j);
            if(checked(g.minimize)){ShowWindow(g.win,SW_MINIMIZE);geo::region::WindowsRegionSelector::flushCompositor();}
            geo::region::NativeGrabber grabber;
            geo::region::Outcome outcome{geo::region::Action::Capture,{j.cfg.x,j.cfg.y,j.cfg.x+j.cfg.width,j.cfg.y+j.cfg.height},{},GetTickCount64()};
            armNativeFrame(j,grabber,outcome);
        }
        launchJob(std::move(j));
    }catch(const std::exception& e){ShowWindow(g.win,SW_RESTORE);error(widen(e.what()));}
}
void cancelRecording(){if(g.busy){if(g.faceActive&&!g.phaseProcessing&&!g.closing){if(!g.faceFinish){g.faceStopClock.store(geo::qpc100ns());g.faceFinish=true;}
        status(g.faceContinuous?L"Saving recording and continuous audio...":L"Saving selected face scenes...");EnableWindow(g.cancel,FALSE);return;}g.stopped=true;stopAnnotations();EnableWindow(g.cancel,FALSE);status(g.phaseProcessing?L"Canceling video processing...":L"Canceling current operation...");}}
void finish(Result& r){
    stopAnnotations();
    if(g.worker.joinable())g.worker.join();
    if(!g.closing&&IsIconic(g.win))ShowWindow(g.win,SW_RESTORE);
    KillTimer(g.win,TIMER);g.phaseRecording=false;g.phaseProcessing=false;g.latestLog=r.log;
    if(!g.annotationWarning.empty()){
        try{std::ofstream log(r.log,std::ios::binary|std::ios::app);if(log)log<<"\n--- Annotation warning ---\n"<<toUtf8(g.annotationWarning)<<"\n";}catch(...){}
        if(!r.canceled&&!g.closing)MessageBoxW(g.win,(L"Annotation overlay warning: "+g.annotationWarning+L"\nThe original recording process has not been changed.").c_str(),APP,MB_OK|MB_ICONWARNING);
    }
    if(r.success){
        g.latest=r.file;g.latestEncoder=r.encoder;g.latestAudio=r.audioFile;g.latestAudioOnly=r.audioOnly;
        SendMessageW(g.progress,PBM_SETPOS,100,0);
        std::error_code ec;auto bytes=fs::file_size(r.file,ec);auto size=ec?0.0:bytes/1048576.0;
        wchar_t b[160];
        if(r.audioOnly)swprintf(b,160,L"%.2f MiB M4A · AAC · File clipboard only",size);
        else if(!r.audioFile.empty())swprintf(b,160,L"%.2f MiB MP4 · Separate continuous M4A saved · %ls",size,r.encoder.c_str());
        else swprintf(b,160,L"%.2f MiB MP4 · %.2f MiB Base64 (estimate) · %ls",size,size*4/3,r.encoder.c_str());
        txt(g.detail,b);txt(g.last,r.file.filename().wstring());status(r.message);
        std::wstring warnings;
        if(!g.closing&&!g.stopped.load()&&!r.enhancementCanceled&&!r.audioOnly&&checked(g.sidecars))try{exportSidecars(true);}catch(const std::exception& e){warnings+=L"Export: "+widen(e.what())+L"\n";}
        const bool doCopy=!g.closing&&!g.stopped.load()&&!r.enhancementCanceled&&(checked(g.autoCopy)||g.forceCopyOnce);g.forceCopyOnce=false;
        if(doCopy)try{copyResult();}catch(const std::exception& e){warnings+=L"Clipboard: "+widen(e.what())+L"\n";}
        if(!warnings.empty()){status(L"Recording saved; output or clipboard needs attention.");if(!g.closing)MessageBoxW(g.win,warnings.c_str(),APP,MB_OK|MB_ICONWARNING);}
        if(!r.audioNote.empty()){status(L"MP4 saved. See recording warning.");if(!g.closing)MessageBoxW(g.win,r.audioNote.c_str(),APP,MB_OK|MB_ICONWARNING);}
        if(!r.recordingNote.empty()){
            status((r.audioFile.empty()?std::wstring(L"MP4 saved. "):std::wstring(L"MP4 + M4A saved. "))+r.recordingNote);
            try{std::ofstream log(r.log,std::ios::app);log<<"\nRecording note: "<<toUtf8(r.recordingNote)<<"\n";}catch(...){}
        }
        
        if(r.sourceFallback&&warnings.empty())status(r.message);
    }else{g.forceCopyOnce=false;status(r.message);txt(g.detail,r.canceled?L"Canceled":L"See diagnostic log for details");SendMessageW(g.progress,PBM_SETPOS,0,0);if(!r.canceled&&!g.closing)MessageBoxW(g.win,r.message.c_str(),APP,MB_OK|MB_ICONERROR);}
    if(g.trackOverlay){DestroyWindow(g.trackOverlay);g.trackOverlay=nullptr;}
    g.nativeActive=false;g.faceActive=false;txt(g.cancel,L"Cancel");setBusy(false);
    if(g.closing){DestroyWindow(g.win);return;}
    if(IsIconic(g.win))ShowWindow(g.win,SW_RESTORE);
    FlashWindow(g.win,TRUE);
}

constexpr UINT WM_AUDIO=WM_APP+4;
struct AudioResult { std::vector<std::wstring> devices; std::wstring message; };
void scanAudio(){
    if(g.busy||g.scanning)return;
    auto ff=tool(L"ffmpeg.exe");
    if(ff.empty()){error(L"Install FFmpeg before scanning audio devices.");return;}
    g.scanning=true;EnableWindow(g.audioMode,FALSE);EnableWindow(g.audio,FALSE);EnableWindow(g.audioScan,FALSE);EnableWindow(g.start,FALSE);status(L"Scanning DirectShow audio devices...");
    try{g.worker=std::thread([ff]{
        auto r=std::make_unique<AudioResult>();
        fs::path p;
        try {
            p=fs::temp_directory_path()/(L"geo_audio_"+stamp()+L".log");
            run(ff,{L"-hide_banner",L"-list_devices",L"true",L"-f",L"dshow",L"-i",L"dummy"},p,12,false);
            std::ifstream in(p,std::ios::binary);std::string line;bool inAudio=false;
            while(std::getline(in,line)){
                if(line.find("DirectShow audio devices")!=std::string::npos){inAudio=true;continue;}
                if(line.find("DirectShow video devices")!=std::string::npos){inAudio=false;continue;}
                if(line.find("Alternative name")!=std::string::npos)continue;
                if(line.find("(audio)")==std::string::npos&&(!inAudio||line.find("(video)")!=std::string::npos))continue;
                auto a=line.find('"'),b=line.rfind('"');
                if(a!=std::string::npos&&b>a){auto dev=widen(line.substr(a+1,b-a-1));if(std::find(r->devices.begin(),r->devices.end(),dev)==r->devices.end())r->devices.push_back(dev);}
            }
            r->message=r->devices.empty()?L"No DirectShow audio device found. Try native Windows audio modes.":L"Audio devices found. Choose a microphone or Stereo Mix if available.";
        }catch(const std::exception& e){r->message=widen(e.what());}
        std::error_code ec;if(!p.empty())fs::remove(p,ec);
        if(PostMessageW(g.win,WM_AUDIO,0,reinterpret_cast<LPARAM>(r.get())))r.release();
    });}catch(const std::exception& e){g.scanning=false;EnableWindow(g.audioMode,TRUE);EnableWindow(g.start,TRUE);updateAudioControls();error(widen(e.what()));}
}
int CALLBACK browseInitial(HWND hwnd,UINT message,LPARAM,LPARAM data){
    if(message==BFFM_INITIALIZED&&data)SendMessageW(hwnd,BFFM_SETSELECTIONW,TRUE,data);
    return 0;
}
void chooseFolder(){
    auto initial=wtext(g.dir);
    BROWSEINFOW bi{};bi.hwndOwner=g.win;bi.lpszTitle=L"Choose where to save MP4 files";
    bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;bi.lpfn=browseInitial;
    bi.lParam=reinterpret_cast<LPARAM>(initial.c_str());
    PIDLIST_ABSOLUTE p=SHBrowseForFolderW(&bi);
    if(p){wchar_t path[MAX_PATH]{};if(SHGetPathFromIDListW(p,path)){txt(g.dir,path);schedulePreferences(true);}CoTaskMemFree(p);}
}

struct TrackingDialog {geo::face::ContinuityOptions audio;geo::tracking::Options opts;bool filling=false;};
fs::path trackingProfilePath(int kind,int slot){return userPreferencesPath().parent_path()/((kind?std::wstring(L"object-target-profile-"):std::wstring(L"face-target-profile-"))+std::to_wstring(slot)+L".yml");}
INT_PTR CALLBACK faceDialogProc(HWND d,UINT msg,WPARAM wp,LPARAM lp){
    auto* data=reinterpret_cast<TrackingDialog*>(GetWindowLongPtrW(d,DWLP_USER));
    auto fill=[&](const geo::tracking::Options& o){
        if(data)data->filling=true;
        SetDlgItemInt(d,IDC_TRACK_CONF,o.confidence,FALSE);
        SetDlgItemInt(d,IDC_TRACK_SIM,o.similarity,FALSE);
        SetDlgItemInt(d,IDC_TRACK_INTERVAL,o.interval,FALSE);
        SetDlgItemInt(d,IDC_TRACK_LOST,o.lostMs,FALSE);
        SetDlgItemInt(d,IDC_TRACK_RESUME,o.resumeMs,FALSE);
        SetDlgItemInt(d,IDC_TRACK_SIZE,o.minSize,FALSE);
        SetDlgItemInt(d,IDC_TRACK_SMOOTH,o.smoothing,FALSE);
        SetDlgItemInt(d,IDC_TRACK_OBJ,o.objectScore,FALSE);
        SetDlgItemInt(d,IDC_TRACK_BUFFER,o.bufferMs,FALSE);
        SetDlgItemInt(d,IDC_TRACK_MAXSIDE,o.maxSide,FALSE);
        if(data)data->filling=false;
    };
    auto refresh=[&]{
        bool on=IsDlgButtonChecked(d,IDC_FACE_AUDIO_CONTINUE)==BST_CHECKED;
        EnableWindow(GetDlgItem(d,IDC_FACE_FALLBACK),on);
        SetDlgItemTextW(d,IDC_FACE_INFO,L"Auto duration: active video, or elapsed with continuous audio. Pre-buffer may include absent targets. Search cap 0 = automatic; manual cap max 1800 s.");
    };
    if(msg==WM_INITDIALOG){
        data=reinterpret_cast<TrackingDialog*>(lp);SetWindowLongPtrW(d,DWLP_USER,reinterpret_cast<LONG_PTR>(data));auto& o=data->opts;fill(o);
        auto combo=[&](int id,std::initializer_list<const wchar_t*> items,int selected){auto h=GetDlgItem(d,id);for(auto item:items)comboAdd(h,item);setSelection(h,selected);};
        combo(IDC_TRACK_KIND,{L"Face recognition",L"Custom object tracking"},o.kind);
        combo(IDC_TRACK_PRESET,{L"Custom",L"Performance",L"Balanced",L"High accuracy"},geo::tracking::presetFor(o));
        combo(IDC_TRACK_DURATION,{L"Automatic (original)",L"Active video time",L"Elapsed session time",L"Manual stop (safety cap)"},o.durationMode);
        combo(IDC_TRACK_BACKEND,{L"CPU (recommended)",L"Auto benchmark",L"OpenCL (safe fallback)"},o.backend);
        combo(IDC_TRACK_FPS,{L"15 FPS (original)",L"30 FPS",L"60 FPS"},o.fpsMode);
        SetDlgItemInt(d,IDC_TRACK_QUEUE,o.queueMs,FALSE);
        SetDlgItemInt(d,IDC_TRACK_DEBOUNCE,o.sceneDebounceMs,FALSE);
        SetDlgItemInt(d,IDC_TRACK_MARGIN,o.margin,FALSE);
        SetDlgItemInt(d,IDC_TRACK_SEARCH,o.activeSearchSec,FALSE);
        SetDlgItemInt(d,IDC_TRACK_MANUAL,o.manualCapSec,FALSE);
        combo(IDC_TRACK_PROFILE,{L"Choose fresh target",L"Choose and save profile",L"Load saved profile"},o.profile);
        combo(IDC_TRACK_SLOT,{L"1",L"2",L"3",L"4",L"5"},o.profileSlot-1);
        combo(IDC_FACE_FALLBACK,{L"Black video + audio",L"Freeze frame + audio",L"Separate continuous M4A",L"Black MP4 + separate M4A",L"Freeze MP4 + separate M4A"},data->audio.fallback);
        CheckDlgButton(d,IDC_FACE_AUDIO_CONTINUE,data->audio.enabled?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_REACQUIRE,o.reacquire?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_MULTIANGLE,o.multiAngle?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_OCCLUSION,o.occlusion?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_DIAG,o.diagnostics?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_ADAPT,o.adaptive?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_SCENE,o.scene?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_CROP,o.crop?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_ALL,o.all?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(d,IDC_TRACK_MULTI,o.multi?BST_CHECKED:BST_UNCHECKED);
        refresh();return TRUE;
    }
    if(msg==WM_COMMAND&&data){
        if(LOWORD(wp)==IDC_FACE_AUDIO_CONTINUE){refresh();return TRUE;}
        if(LOWORD(wp)==IDC_TRACK_PRESET&&HIWORD(wp)==CBN_SELCHANGE){
            int p=selected(GetDlgItem(d,IDC_TRACK_PRESET));auto o=data->opts;BOOL ok=FALSE;auto buffer=GetDlgItemInt(d,IDC_TRACK_BUFFER,&ok,FALSE);if(ok&&buffer<=10000)o.bufferMs=int(buffer);
            geo::tracking::applyPreset(o,p);
            if(p>0)fill(o);return TRUE;
        }
        if(HIWORD(wp)==EN_CHANGE&&!data->filling){
            int id=LOWORD(wp);
            if(id==IDC_TRACK_CONF||id==IDC_TRACK_SIM||id==IDC_TRACK_INTERVAL||id==IDC_TRACK_LOST||
               id==IDC_TRACK_RESUME||id==IDC_TRACK_SIZE||id==IDC_TRACK_SMOOTH||id==IDC_TRACK_OBJ||id==IDC_TRACK_MAXSIDE)
                setSelection(GetDlgItem(d,IDC_TRACK_PRESET),0);
        }
        if(LOWORD(wp)==IDC_TRACK_CLEAR){
            if(MessageBoxW(d,L"Delete the saved local profile for the selected tracking type?",APP,MB_YESNO|MB_ICONQUESTION)==IDYES){
                std::error_code ec;try{fs::remove(trackingProfilePath(selected(GetDlgItem(d,IDC_TRACK_KIND)),1+std::max(0,selected(GetDlgItem(d,IDC_TRACK_SLOT)))),ec);}catch(...){ec=std::make_error_code(std::errc::io_error);}
                MessageBoxW(d,ec?L"Profile could not be deleted.":L"Saved profile cleared.",APP,MB_OK);
                setSelection(GetDlgItem(d,IDC_TRACK_PROFILE),0);
            }return TRUE;
        }
        if(LOWORD(wp)==IDOK){
            try{
                auto candidate=*data;auto& o=candidate.opts;
                auto n=[&](int id,int a,int b){return number(GetDlgItem(d,id),a,b,L"tracking value");};
                o.confidence=n(IDC_TRACK_CONF,10,99);
                o.similarity=n(IDC_TRACK_SIM,20,99);
                o.interval=n(IDC_TRACK_INTERVAL,16,1000);
                o.lostMs=n(IDC_TRACK_LOST,0,3000);
                o.resumeMs=n(IDC_TRACK_RESUME,0,2000);
                o.minSize=n(IDC_TRACK_SIZE,16,128);
                o.smoothing=n(IDC_TRACK_SMOOTH,0,100);
                o.objectScore=n(IDC_TRACK_OBJ,40,99);
                o.bufferMs=n(IDC_TRACK_BUFFER,0,10000);
                o.maxSide=n(IDC_TRACK_MAXSIDE,480,1600);
                o.reacquire=IsDlgButtonChecked(d,IDC_TRACK_REACQUIRE)==BST_CHECKED;
                o.multiAngle=IsDlgButtonChecked(d,IDC_TRACK_MULTIANGLE)==BST_CHECKED;
                o.occlusion=IsDlgButtonChecked(d,IDC_TRACK_OCCLUSION)==BST_CHECKED;
                o.diagnostics=IsDlgButtonChecked(d,IDC_TRACK_DIAG)==BST_CHECKED;
                o.adaptive=IsDlgButtonChecked(d,IDC_TRACK_ADAPT)==BST_CHECKED;
                o.scene=IsDlgButtonChecked(d,IDC_TRACK_SCENE)==BST_CHECKED;
                o.crop=IsDlgButtonChecked(d,IDC_TRACK_CROP)==BST_CHECKED;
                o.all=IsDlgButtonChecked(d,IDC_TRACK_ALL)==BST_CHECKED;
                o.multi=IsDlgButtonChecked(d,IDC_TRACK_MULTI)==BST_CHECKED;
                o.kind=std::clamp(selected(GetDlgItem(d,IDC_TRACK_KIND)),0,1);o.durationMode=std::clamp(selected(GetDlgItem(d,IDC_TRACK_DURATION)),0,3);o.profile=std::clamp(selected(GetDlgItem(d,IDC_TRACK_PROFILE)),0,2);
                o.profileSlot=1+std::clamp(selected(GetDlgItem(d,IDC_TRACK_SLOT)),0,4);
                o.backend=std::clamp(selected(GetDlgItem(d,IDC_TRACK_BACKEND)),0,2);
                o.fpsMode=std::clamp(selected(GetDlgItem(d,IDC_TRACK_FPS)),0,2);
                o.queueMs=n(IDC_TRACK_QUEUE,100,2000);
                o.sceneDebounceMs=n(IDC_TRACK_DEBOUNCE,0,2000);
                o.margin=n(IDC_TRACK_MARGIN,0,25);
                o.activeSearchSec=n(IDC_TRACK_SEARCH,0,1800);
                o.manualCapSec=n(IDC_TRACK_MANUAL,60,1800);
                candidate.audio.enabled=IsDlgButtonChecked(d,IDC_FACE_AUDIO_CONTINUE)==BST_CHECKED;
                candidate.audio.fallback=std::clamp(selected(GetDlgItem(d,IDC_FACE_FALLBACK)),0,4);
                auto old=g.preferences;
                g.preferences.tracking=candidate.opts;g.preferences.faceContinuity=candidate.audio;
                if(!persistPreferences(true)){
                    g.preferences=old;
                    throw std::runtime_error("Settings were not verified. No new settings applied. "+toUtf8(g.settingsErrorText));
                }
                *data=candidate;
                MessageBoxW(d,(L"Settings saved, verified from disk, and applied.\n\n"+g.preferencesPath.wstring()).c_str(),APP,MB_OK|MB_ICONINFORMATION);
                EndDialog(d,IDOK);
            }catch(const std::exception& e){MessageBoxW(d,widen(e.what()).c_str(),APP,MB_OK|MB_ICONWARNING);}return TRUE;
        }
        if(LOWORD(wp)==IDCANCEL){EndDialog(d,IDCANCEL);return TRUE;}
    }
    if(msg==WM_CLOSE){EndDialog(d,IDCANCEL);return TRUE;}return FALSE;
}
void faceOptions(){
    if(g.busy||g.scanning||g.qualityDialogOpen||g.facePicking||g.regionSelector.active()||g.hasPendingRegion)return;
    TrackingDialog data{g.preferences.faceContinuity,g.preferences.tracking};g.qualityDialogOpen=true;
    auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_FACE_OPTIONS),g.win,faceDialogProc,reinterpret_cast<LPARAM>(&data));
    g.qualityDialogOpen=false;
    if(result==IDOK){setBusy(false);}
    else if(result==-1)error(L"Unable to open tracking settings.");
}
void selectRegion(bool faceMode){
    if(g.regionSelector.active()||g.hasPendingRegion||g.busy||g.scanning||g.qualityDialogOpen||g.facePicking)return;
    persistPreferences();
    try{
        g.armedJob=std::make_unique<Job>(prepareJob(virtualScreen()));
        g.armedGrabber=std::make_unique<geo::region::NativeGrabber>();
        g.stopped=false;
        status(L"Preparing encoder and capture engine...");
        UpdateWindow(g.win);
        g.armedJob->faceMode=faceMode;
        if(faceMode){
            if(g.armedJob->ffprobe.empty())throw std::runtime_error("Face Tracking requires FFprobe.");
            if(g.armedJob->audioMode==geo::AudioMode::DirectShow)throw std::runtime_error("Face Tracking requires WASAPI audio (or None).");
            g.armedJob->faceContinuity=geo::face::continuityMode(g.preferences.faceContinuity);
            if(geo::face::continuous(g.armedJob->faceContinuity)&&!geo::nativeAudio(g.armedJob->audioMode))
                throw std::runtime_error("Continuous audio requires System, Microphone or Both. Choose one or disable Face options.");
            g.armedJob->cfg.fps=geo::tracking::captureFps(g.preferences.tracking);
            g.armedJob->tracking=g.preferences.tracking;
            g.armedJob->trackingProfile=trackingProfilePath(g.armedJob->tracking.kind,g.armedJob->tracking.profileSlot);
            g.armedJob->faceEngine=std::make_unique<geo::face::Engine>(moduleDir(),g.armedJob->tracking);
        }
        armStreaming(*g.armedJob);
    }catch(const std::exception& e){g.armedJob.reset();g.armedGrabber.reset();error(widen(e.what()));return;}
    RECT v=virtualScreen();
    geo::region::Rect vb{int(v.left),int(v.top),int(v.right),int(v.bottom)};
    geo::region::Rect last{};
    if(g.hasCustom)last={int(g.custom.left),int(g.custom.top),int(g.custom.right),int(g.custom.bottom)};
    g.hasPendingRegion=false;
    const uint64_t expectedSession=++g.activeRegionSession;
    ShowWindow(g.win,SW_MINIMIZE);
    auto opts=g.preferences.selector;
    // Rectangle is ALWAYS adjustable, without a Shift requirement.
    // Preserve the user's restore preference; Shift optionally restores last.
    if(faceMode){opts.restoreLastSelection=false;opts.showToolbar=true;}
    else{
        if(GetKeyState(VK_SHIFT)&0x8000)opts.restoreLastSelection=true;
        opts.showToolbar=true;
    }
    bool ok=g.regionSelector.start(g.win,vb,opts,last,[expectedSession](geo::region::Outcome outcome){
        if(expectedSession!=g.activeRegionSession)return;
        if(outcome.action==geo::region::Action::Capture||outcome.action==geo::region::Action::CaptureCopy){
            try{
                if(!g.armedJob||!g.armedGrabber)throw std::runtime_error("Region capture was not armed.");
                armNativeFrame(*g.armedJob,*g.armedGrabber,outcome);
            }catch(const std::exception& e){
                outcome={geo::region::Action::Cancel,{}};
                g.armedJob.reset();ShowWindow(g.win,SW_RESTORE);error(widen(e.what()));
            }
        }
        g.pendingRegionOutcome=std::move(outcome);
        g.armedGrabber.reset();
        g.pendingRegionSession=expectedSession;
        g.hasPendingRegion=true;
        if(!PostMessageW(g.win,WM_REGION,0,static_cast<LPARAM>(expectedSession))){
            const DWORD err=GetLastError();
            g.hasPendingRegion=false;g.armedJob.reset();
            {
                std::lock_guard<std::mutex> lock(g.diagMutex);
                g.selectorDiagLog+="PostMessageW(WM_REGION) failed error="+std::to_string(err)+"\n";
            }
            ShowWindow(g.win,SW_RESTORE);
            SetForegroundWindow(g.win);
            error(L"Could not complete region selection (Windows error "+std::to_wstring(err)+L").");
        }
    },[](const std::string& line){
        std::lock_guard<std::mutex> lock(g.diagMutex);
        if(g.selectorDiagLog.size()<256*1024)g.selectorDiagLog+=line;
    },false);
    if(!ok){g.armedJob.reset();g.armedGrabber.reset();ShowWindow(g.win,SW_RESTORE);error(L"Cannot open region selector.");}
}
HWND child(const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int w,int h,int id=0,DWORD ex=0,HFONT font=nullptr){
    HWND c=CreateWindowExW(ex,cls,label,WS_CHILD|WS_VISIBLE|style,x,y,w,h,g.win,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font?font:g.font),TRUE);return c;
}
HWND label(const wchar_t* text,int x,int y,int w,int h=22,HFONT f=nullptr){return child(L"STATIC",text,SS_LEFT,x,y,w,h,0,0,f);}
HWND button(const wchar_t* text,int id,int x,int y,int w,int h=32,bool setting=false){
    auto c=child(L"BUTTON",text,WS_TABSTOP|BS_OWNERDRAW,x,y,w,h,id);
    if(setting) { g.settings.push_back(c); }
    return c;
}
HWND edit(const wchar_t* text,int id,int x,int y,int w,int h=27,bool numeric=false){
    auto c=child(L"EDIT",text,WS_TABSTOP|ES_AUTOHSCROLL|(numeric?ES_NUMBER:0),x,y,w,h,id,WS_EX_CLIENTEDGE);
    g.settings.push_back(c);return c;
}
HWND combo(int id,int x,int y,int w,std::initializer_list<const wchar_t*> items,int selection=0,bool editable=false){
    auto c=child(L"COMBOBOX",L"",WS_TABSTOP|WS_VSCROLL|(editable?CBS_DROPDOWN:CBS_DROPDOWNLIST),x,y,w,260,id);
    for(auto s:items) { comboAdd(c,s); }
    if(items.size()) { setSelection(c,selection); }
    g.settings.push_back(c);return c;
}
HWND check(const wchar_t* text,int id,int x,int y,int w,bool enabled){
    auto c=child(L"BUTTON",text,WS_TABSTOP|BS_AUTOCHECKBOX,x,y,w,25,id);SendMessageW(c,BM_SETCHECK,enabled?BST_CHECKED:BST_UNCHECKED,0);g.settings.push_back(c);return c;
}
void rounded(HDC dc,const RECT& r,COLORREF fill,COLORREF edge,int radius=14){
    HBRUSH brush=CreateSolidBrush(fill);HPEN pen=CreatePen(PS_SOLID,1,edge);
    auto oldB=SelectObject(dc,brush),oldP=SelectObject(dc,pen);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    SelectObject(dc,oldP);SelectObject(dc,oldB);DeleteObject(pen);DeleteObject(brush);
}
void paintChrome(HDC dc,HWND win){
    RECT r{};GetClientRect(win,&r);FillRect(dc,&r,g.bg);
    RECT header{0,0,r.right,79};FillRect(dc,&header,g.headerBrush);
    if(g.icon)DrawIconEx(dc,22,15,g.icon,50,50,0,nullptr,DI_NORMAL);
    auto old=SelectObject(dc,g.heading);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(247,250,255));
    RECT title{84,13,730,48};DrawTextW(dc,L"Geo Instant Screen Capture",-1,&title,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    SelectObject(dc,g.smallFont);SetTextColor(dc,RGB(182,202,234));
    RECT sub{86,48,750,67};DrawTextW(dc,L"MP4 & Base64  /  GPU & Direct MP4  /  v1.5.4",-1,&sub,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    RECT local{720,21,890,57};SetTextColor(dc,RGB(120,232,211));DrawTextW(dc,L"LOCAL RECORDING",-1,&local,DT_SINGLELINE|DT_RIGHT|DT_VCENTER);
    SelectObject(dc,old);
    for(RECT card: {RECT{16,88,894,222},RECT{16,231,894,343},RECT{16,352,894,494},RECT{16,503,894,652}})
        rounded(dc,card,PANEL,BORDER,18);
}
bool drawButton(const DRAWITEMSTRUCT* item){
    if(!item||item->CtlType!=ODT_BUTTON)return false;
    auto dc=item->hDC;auto r=item->rcItem;
    bool primary=item->CtlID==START||item->CtlID==REGION||item->CtlID==FREEHAND,disabled=(item->itemState&ODS_DISABLED)!=0,pressed=(item->itemState&ODS_SELECTED)!=0;
    COLORREF fill=disabled?RGB(235,239,246):primary?(pressed?RGB(16,79,177):ACCENT):(pressed?RGB(226,235,250):RGB(246,249,253));
    if(item->CtlID==FREEHAND&&!disabled)fill=pressed?RGB(12,105,100):RGB(13,148,136);
    COLORREF edge=primary&&!disabled?fill:BORDER;
    FillRect(dc,&r,g.panel);
    rounded(dc,r,fill,edge,12);
    auto oldFont=SelectObject(dc,primary?g.section:g.font);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,disabled?RGB(139,152,173):primary?RGB(255,255,255):TEXT);
    auto label=wtext(item->hwndItem);
    RECT tr=r;InflateRect(&tr,-5,-3);DrawTextW(dc,label.c_str(),-1,&tr,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
    if((item->itemState&ODS_FOCUS)&&!disabled){RECT focus=r;InflateRect(&focus,-4,-4);DrawFocusRect(dc,&focus);}
    SelectObject(dc,oldFont);return true;
}
void createUi(){
    g.font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    g.heading=CreateFontW(-27,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    g.section=CreateFontW(-16,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    g.smallFont=CreateFontW(-14,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    g.bg=CreateSolidBrush(BG);g.panel=CreateSolidBrush(PANEL);g.headerBrush=CreateSolidBrush(HEADER);
    g.icon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDI_GEO_CAPTURE));
    label(L"CAPTURE SOURCE",32,97,310,20,g.section);
    g.annEnabled=check(L"Annotation tools",ANN_ENABLE,350,94,174,true);
    g.annHalo=check(L"Cursor highlight",ANN_HALO,534,94,172,true);
    button(L"Annotation help",ANN_HELP,716,94,162,25);
    g.source=combo(SOURCE,32,121,360,{});button(L"Refresh",REFRESH,400,120,80,30,true);
    button(L"Rectangle",REGION,488,120,120,30,true);
    button(L"AI Face Tracking",FREEHAND,616,120,150,30,true);
    g.faceSettings=button(L"Face options",FREEHAND_OPTIONS,774,120,104,30,true);
    label(L"Duration (sec)",32,156,138,20,g.smallFont);label(L"Frame rate",180,156,138,20,g.smallFont);label(L"Legacy resolution",328,156,138,20,g.smallFont);label(L"Legacy bitrate (kbps)",476,156,192,20,g.smallFont);label(L"Encoder",678,156,200,20,g.smallFont);
    g.duration=edit(L"10",DURATION,32,179,138,28,true);
    g.fps=combo(FPS,180,179,138,{L"15 FPS",L"24 FPS",L"30 FPS",L"60 FPS"},2);
    g.resolution=combo(RESOLUTION,328,179,138,{L"480p",L"720p",L"1080p",L"Native"},1);
    g.bitrate=edit(L"1000",BITRATE,476,179,192,28,true);
    g.encoder=combo(ENCODER,678,179,200,{L"Auto (GPU → CPU)",L"CPU (libx264)",L"NVIDIA → CPU",L"Intel → CPU",L"AMD → CPU"},0);
    label(L"AUDIO CAPTURE",32,240,350,20,g.section);
    g.cursor=check(L"Show cursor",CURSOR,743,237,135,true);
    g.audioMode=combo(AUDIO_MODE,32,266,286,{L"System audio (WASAPI)",L"Microphone (WASAPI)",L"System audio + microphone",L"DirectShow device",L"No audio"},0);
    g.audio=combo(AUDIO,328,266,382,{L"Select or type a device"},0,true);
    g.audioScan=button(L"Scan DirectShow",AUDIO_SCAN,720,265,158,30,true);
    g.audioHint=label(L"",32,306,846,25,g.smallFont);
    label(L"CLIPBOARD & OUTPUT",32,361,410,20,g.section);
    g.qualitySettings=button(L"Video quality: High",QUALITY_SETTINGS,650,355,228,26,true);
    g.mode=combo(MODE,32,383,678,{L"Raw Base64 text",L"Data URL (video/mp4)",L"HTML video embed + rich HTML",L"JavaScript video embed",L"Actual MP4 file (CF_HDROP)",L"Hybrid: HTML + MP4 file"},2);
    button(L"Format help",HELP,720,382,158,30);
    g.autoCopy=check(L"Auto-copy when finished",AUTOCOPY,32,416,270,true);
    g.sidecars=check(L"Save all Base64 exports",SIDECARS,313,416,268,false);
    g.minimize=check(L"Minimize during recording",MINIMIZE,600,416,278,true);
    label(L"Save MP4 to",32,442,390,20,g.smallFont);
    g.dir=edit(defaultDir().wstring().c_str(),DIR,32,462,678,26);
    button(L"Browse...",BROWSE,720,460,158,29,true);
    g.status=label(L"Ready. Choose Rectangle or AI Face Tracking.",32,512,846,24,g.section);
    g.progress=child(PROGRESS_CLASSW,L"",PBS_SMOOTH,32,539,846,12);
    SendMessageW(g.progress,PBM_SETRANGE32,0,100);SendMessageW(g.progress,PBM_SETBARCOLOR,0,ACCENT);
    g.detail=label(L"10 sec minimum · Ctrl+Shift+R starts selected source or cancels",32,555,846,20,g.smallFont);
    g.start=button(L"START RECORDING",START,32,579,228,40);
    g.cancel=button(L"Cancel",CANCEL,270,579,94,40);
    g.copy=button(L"Copy output",COPY,374,579,115,40);
    g.open=button(L"Play MP4",OPEN,499,579,108,40);
    g.preview=button(L"HTML preview",PREVIEW,617,579,143,40);
    g.folder=button(L"Folder",FOLDER,770,579,108,40);
    g.last=label(L"No recording yet",32,625,550,22,g.smallFont);
    g.playAudio=button(L"Play audio",PLAY_AUDIO,590,621,120,29);
    g.log=button(L"Diagnostic log",LOG,720,621,158,29);
    label(L"Offline capture · AAC audio in MP4 · Clipboard depends on the destination.",32,659,592,20,g.smallFont);
    g.settingsStatus=label(L"Loading settings...",632,659,246,20,g.smallFont);
    restorePreferences();if(g.savedPreferences.empty())persistPreferences();setBusy(false);
    if(!RegisterHotKey(g.win,HOTKEY,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,'R'))
        txt(g.detail,L"10 sec minimum · Global shortcut unavailable; use Start button.");
    if(tool(L"ffmpeg.exe").empty())status(L"FFmpeg missing. Run Reuse_FFmpeg_Dependencies.cmd.");
}

INT_PTR CALLBACK qualityDialogProc(HWND dialog,UINT msg,WPARAM wp,LPARAM lp){
    auto q=reinterpret_cast<geo::quality::Options*>(GetWindowLongPtrW(dialog,DWLP_USER));
    auto ctrl=[&](int id){return GetDlgItem(dialog,id);};
    auto enabled=[&]{
        bool on=selected(ctrl(IDC_QUALITY_MODE))>0;
        for(int id:{IDC_QUALITY_CODEC,IDC_QUALITY_RES,IDC_QUALITY_SHARP,IDC_QUALITY_COLOR,IDC_QUALITY_DENOISE,IDC_QUALITY_444,IDC_QUALITY_KEEP})
            EnableWindow(ctrl(id),on);
        bool custom=on&&selected(ctrl(IDC_QUALITY_RES))==4;
        for(int id:{IDC_QUALITY_WIDTH,IDC_QUALITY_HEIGHT,IDC_QUALITY_SCALING})EnableWindow(ctrl(id),custom);
        SetDlgItemTextW(dialog,IDC_QUALITY_INFO,on?
            L"Quality modes record native pixels; main-window FPS and encoder apply. Custom Fit preserves aspect within bounds; Fill crops; Stretch distorts; Pad adds black bars for exact dimensions. H.264 / 4:2:0 is best for browser playback.":
            L"Original mode keeps the v1.3.2 recording path. Main-window resolution and bitrate apply; no post-processing.");
    };
    if(msg==WM_INITDIALOG){
        q=reinterpret_cast<geo::quality::Options*>(lp);
        if(!q)return FALSE;
        SetWindowLongPtrW(dialog,DWLP_USER,reinterpret_cast<LONG_PTR>(q));
        auto fill=[&](int id,std::initializer_list<const wchar_t*> items,int index){for(auto item:items)comboAdd(ctrl(id),item);setSelection(ctrl(id),index);};
        fill(IDC_QUALITY_MODE,{L"Original / Instant",L"Balanced",L"High quality (recommended)",L"Ultra quality"},q->mode);
        fill(IDC_QUALITY_CODEC,{L"H.264 (compatible)",L"H.265 / HEVC",L"AV1 (slower / modern)"},q->codec);
        fill(IDC_QUALITY_RES,{L"Native source",L"Fit 1920 x 1080",L"Fit 2560 x 1440",L"Fit 3840 x 2160",L"Custom dimensions"},q->resolution);
        SetDlgItemInt(dialog,IDC_QUALITY_WIDTH,q->customWidth,FALSE);
        SetDlgItemInt(dialog,IDC_QUALITY_HEIGHT,q->customHeight,FALSE);
        fill(IDC_QUALITY_SCALING,{L"Fit (aspect ratio)",L"Fill (center crop)",L"Stretch (exact)",L"Pad (black bars)"},q->scalingMode);
        fill(IDC_QUALITY_SHARP,{L"Off",L"Light",L"Moderate",L"Adaptive (upscale only)"},q->sharpen);
        for(auto entry:{std::pair{IDC_QUALITY_COLOR,q->color},std::pair{IDC_QUALITY_DENOISE,q->denoise},std::pair{IDC_QUALITY_444,q->chroma444},std::pair{IDC_QUALITY_KEEP,q->keepOriginal}})
            SendMessageW(ctrl(entry.first),BM_SETCHECK,entry.second?BST_CHECKED:BST_UNCHECKED,0);
        enabled();return TRUE;
    }
    if(msg==WM_COMMAND){
        if((LOWORD(wp)==IDC_QUALITY_MODE||LOWORD(wp)==IDC_QUALITY_RES)&&HIWORD(wp)==CBN_SELCHANGE){enabled();return TRUE;}
        if(LOWORD(wp)==IDOK&&q){
            if(selected(ctrl(IDC_QUALITY_MODE))>0&&selected(ctrl(IDC_QUALITY_RES))==4){
                int width=0,height=0;
                try{
                    width=number(ctrl(IDC_QUALITY_WIDTH),32,4096,L"custom width");
                    height=number(ctrl(IDC_QUALITY_HEIGHT),32,4096,L"custom height");
                    if(width%2||height%2)throw std::runtime_error("Odd dimensions.");
                }catch(const std::exception&){
                    MessageBoxW(dialog,L"Enter even width and height from 32 to 4096 pixels.",APP,MB_OK|MB_ICONWARNING);return TRUE;
                }
                q->customWidth=width;q->customHeight=height;
                q->scalingMode=selected(ctrl(IDC_QUALITY_SCALING));
            }
            q->mode=selected(ctrl(IDC_QUALITY_MODE));q->codec=selected(ctrl(IDC_QUALITY_CODEC));
            q->resolution=selected(ctrl(IDC_QUALITY_RES));q->sharpen=selected(ctrl(IDC_QUALITY_SHARP));
            q->color=checked(ctrl(IDC_QUALITY_COLOR));q->denoise=checked(ctrl(IDC_QUALITY_DENOISE));
            q->chroma444=checked(ctrl(IDC_QUALITY_444));q->keepOriginal=checked(ctrl(IDC_QUALITY_KEEP));
            *q=geo::quality::normalized(*q);
            EndDialog(dialog,IDOK);return TRUE;
        }
        if(LOWORD(wp)==IDCANCEL){EndDialog(dialog,IDCANCEL);return TRUE;}
    }
    if(msg==WM_CLOSE){EndDialog(dialog,IDCANCEL);return TRUE;}
    return FALSE;
}
void showQualitySettings(){
    if(g.busy||g.qualityDialogOpen)return;
    auto q=g.preferences.quality;
    g.qualityDialogOpen=true;
    auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_QUALITY_SETTINGS),g.win,qualityDialogProc,reinterpret_cast<LPARAM>(&q));
    g.qualityDialogOpen=false;
    if(result==IDOK){g.preferences.quality=q;updateQualityControls();schedulePreferences(true);}
    else if(result==-1)error(L"Unable to open quality settings.");
}
void help(){
    std::wstring message=std::wstring(
      L"Raw Base64: text only.\nData URL: usable by compatible browsers and applications.\nHTML: source as text plus Windows rich HTML clipboard.\nJavaScript: paste into your own authorized web code.\nMP4 file: paste into supported upload/attachment areas.\nHybrid: HTML and file on clipboard; the destination chooses.\n\n"
      L"HTML preview opens a standalone local page with a playable embedded MP4. Some apps reject data URLs or large clipboard payloads.\n\n"
      L"Rectangle: drag, release, move or resize using handles. Click Capture or press Enter to record. Shift on opening restores a saved rectangle. Start records the chosen source.\n\nAI Tracking: open Face options to select face or object mode and tune accuracy, duration, pre-buffer and audio behavior. Choose the rectangle, click Capture, then select face(s) or drag object box(es). Enter confirms multiple/object selections. Ctrl+Shift+R saves. Tracking runs at selectable 15/30/60 FPS output with WASAPI or no audio; actual AI speed depends on hardware. See FACE_TRACKING.md.\n\n"
      L"Windows capture sources record visible desktop pixels. A window source captures its screen rectangle, not a hidden/covered window. Protected content may be black.\n"
      L"System audio uses the default Windows playback device (WASAPI loopback). Microphone mode uses the default microphone. Both mode mixes them; DirectShow remains available. Audio is verified in the MP4 and very quiet signals are reported.\n\n"
      L"All capture is local. Only record content you are authorized to capture.");
    message+=L"\n\nSettings are auto-saved per Windows user in:\n";
    message+=g.preferencesPath.empty()?L"%LOCALAPPDATA%\\GeoInstantScreenCapture\\settings.ini":g.preferencesPath.wstring();
    if(!g.settingsErrorText.empty())message+=L"\n\nSettings issue: "+g.settingsErrorText;
    MessageBoxW(g.win,message.c_str(),APP,MB_OK|MB_ICONINFORMATION);
}
LRESULT CALLBACK mainProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
        case WM_CREATE:g.win=w;createUi();return 0;
        case WM_ERASEBKGND:paintChrome(reinterpret_cast<HDC>(wp),w);return 1;
        case WM_DRAWITEM:if(drawButton(reinterpret_cast<const DRAWITEMSTRUCT*>(lp)))return TRUE;break;
        case WM_CTLCOLORSTATIC:{
            auto dc=reinterpret_cast<HDC>(wp);HWND childWindow=reinterpret_cast<HWND>(lp);RECT r{};GetWindowRect(childWindow,&r);
            POINT p{r.left,r.top};ScreenToClient(w,&p);
            bool footer=p.y>=653;
            SetTextColor(dc,childWindow==g.settingsStatus&&g.settingsError?RGB(173,37,43):
                footer||childWindow==g.audioHint||childWindow==g.detail||childWindow==g.last?MUTED:TEXT);
            SetBkColor(dc,footer?BG:PANEL);return reinterpret_cast<LRESULT>(footer?g.bg:g.panel);
        }
        case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{auto dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,TEXT);SetBkColor(dc,PANEL);return reinterpret_cast<LRESULT>(g.panel);}
        case WM_CTLCOLORBTN:{auto dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,TEXT);SetBkColor(dc,PANEL);return reinterpret_cast<LRESULT>(g.panel);}
        case WM_COMMAND:
            preferenceCommand(LOWORD(wp),HIWORD(wp));
            if(LOWORD(wp)==AUDIO_MODE&&HIWORD(wp)==CBN_SELCHANGE){updateAudioControls();return 0;}
            if(HIWORD(wp)==BN_CLICKED){
            try{switch(LOWORD(wp)){
                case REFRESH:refreshSources();break;
                case REGION:selectRegion(false);break;
                case FREEHAND:selectRegion(true);break;
                case FREEHAND_OPTIONS:faceOptions();break;
                case BROWSE:chooseFolder();break;
                case AUDIO_SCAN:scanAudio();break;
                case START:startRecording();break;
                case CANCEL:cancelRecording();break;
                case COPY:copyResult();break;
                case OPEN:shellOpen(g.latest);break;
                case PLAY_AUDIO:if(!g.latestAudio.empty())shellOpen(g.latestAudio);break;
                case PREVIEW:shellOpen(exportSidecars(false));break;
                case FOLDER:shellOpen(g.latest.parent_path());break;
                case LOG:shellOpen(g.latestLog);break;
                case HELP:help();break;
                case ANN_HELP:annotationHelp();break;
                case QUALITY_SETTINGS:showQualitySettings();break;
                case ANN_ENABLE:updateAnnotationControls();break;
            }}catch(const std::exception& e){error(widen(e.what()));}
            }return 0;
        case WM_HOTKEY:
            if(wp==HOTKEY){if(g.facePicking)return 0;if(g.busy)cancelRecording();else startRecording();return 0;}
            try{g.annotations.hotkey(static_cast<int>(wp));}catch(const std::exception& e){annotationFailure(widen(e.what()));}
            return 0;
        case WM_REGION:{
            if(!g.hasPendingRegion)return 0;
            const uint64_t msgSession=static_cast<uint64_t>(lp);
            if(msgSession!=g.pendingRegionSession||msgSession!=g.activeRegionSession){
                g.hasPendingRegion=false;
                return 0;
            }
            g.hasPendingRegion=false;
            auto outcome=std::move(g.pendingRegionOutcome);
            if(!outcome.confirmed()){
                g.armedJob.reset();g.forceCopyOnce=false;
                ShowWindow(g.win,SW_RESTORE);SetForegroundWindow(g.win);
                status(L"Region selection canceled. Previous region preserved.");
                return 0;
            }
            if(outcome.action==geo::region::Action::SelectOnly){
                g.armedJob.reset();
                g.custom={outcome.rect.left,outcome.rect.top,outcome.rect.right,outcome.rect.bottom};
                g.hasCustom=true;refreshSources(true);schedulePreferences(true);
                g.forceCopyOnce=false;ShowWindow(g.win,SW_RESTORE);SetForegroundWindow(g.win);
                status(L"Custom region selected: "+geo::region::formatDimensionText(outcome.rect,false));
            }else if(outcome.action==geo::region::Action::Capture||outcome.action==geo::region::Action::CaptureCopy){
                try{
                    if(!g.armedJob)throw std::runtime_error("Region first frame is unavailable.");
                    g.forceCopyOnce=outcome.action==geo::region::Action::CaptureCopy;
                    auto job=std::move(*g.armedJob);g.armedJob.reset();
                    if(job.faceMode){
                        struct PickerGuard{PickerGuard(){g.facePicking=true;}~PickerGuard(){g.facePicking=false;}} guard;
                        if(job.tracking.profile==2)job.faceEngine->loadProfile(job.trackingProfile);
                        else{
                            std::vector<GeoFaceBox> faces;
                            if(!job.tracking.kind){faces=job.faceEngine->detect(job.firstFrame,job.cfg.width,job.cfg.height);if(faces.empty())throw std::runtime_error("No face detected. Try a clear frame or lower the detection threshold.");}
                            auto targets=geo::face::pickTargets(g.win,job.firstFrame,job.cfg.width,job.cfg.height,faces,job.tracking.kind!=0,job.tracking.multi);
                            if(targets.faces.empty()&&targets.objects.empty()){g.forceCopyOnce=false;ShowWindow(g.win,SW_RESTORE);status(L"Target selection canceled.");return 0;}
                            if(job.tracking.kind)job.faceEngine->selectObjects(job.firstFrame,job.cfg.width,job.cfg.height,targets.objects);
                            else job.faceEngine->selectMany(targets.faces);
                            if(job.tracking.profile==1)job.faceEngine->saveProfile(job.trackingProfile);
                        }
                        geo::region::WindowsRegionSelector::flushCompositor();
                    }
                    launchJob(std::move(job));
                    // Previous rectangle is retained for Select Only; never turn freehand into an unmasked saved rectangle.
                    if(!outcome.brushSelection&&outcome.path.empty()){
                        g.custom={outcome.rect.left,outcome.rect.top,outcome.rect.right,outcome.rect.bottom};
                        g.hasCustom=true;refreshSources(true);schedulePreferences(true);
                    }
                }catch(const std::exception& e){
                    g.armedJob.reset();g.forceCopyOnce=false;ShowWindow(g.win,SW_RESTORE);error(widen(e.what()));
                }
            }
            return 0;
        }
        case WM_PHASE:{
            std::unique_ptr<Phase> p(reinterpret_cast<Phase*>(lp));g.phase=p->text;g.phaseRecording=p->recording;g.phaseProcessing=p->processing;
            g.phaseStart=p->startTick?p->startTick:GetTickCount64();if(!g.stopped.load())status(g.phase);
            if(g.phaseRecording){
                SendMessageW(g.progress,PBM_SETPOS,0,0);SetWindowTextW(w,L"Recording - Geo Instant Screen Capture");
                if(!g.faceActive)beginAnnotations();
            }else{
                stopAnnotations();
                if(g.faceActive&&!p->processing)SetWindowTextW(w,g.faceContinuous&&g.faceClock.load()>0?L"Face Tracking - Video Paused / Audio Recording":L"Face Tracking - Waiting / Paused");
                if(!g.closing&&IsIconic(w)&&p->processing)ShowWindow(w,SW_RESTORE);
                if(p->processing){
                    if(g.trackOverlay)ShowWindow(g.trackOverlay,SW_HIDE);
                    SetWindowTextW(w,L"Processing - Geo Instant Screen Capture");
                    SendMessageW(g.progress,PBM_SETPOS,0,0);
                    txt(g.detail,L"Processing video in background...");
                }else{
                    SendMessageW(g.progress,PBM_SETPOS,g.phase==L"Validating enhanced video..."?99:0,0);
                    txt(g.detail,g.phase);
                }
            }
            return 0;
        }
        case WM_TIMER:
            if(wp==SETTINGS_TIMER){persistPreferences();return 0;}
            if(wp==ANNOTATION_TIMER){try{g.annotations.tick();}catch(const std::exception& e){annotationFailure(widen(e.what()));}return 0;}
            if(wp==TIMER&&g.busy&&g.faceActive&&!g.phaseProcessing){
            double elapsed=g.faceFrames.load()/double(g.trackFps);
            const auto origin=g.faceClock.load(),stop=g.faceStopClock.load();
            double session=origin?std::clamp(double((stop?stop:geo::qpc100ns())-origin)/10000000.0,0.0,double(g.trackWallSeconds)):0.0;
            double progress=g.trackWallProgress?session:elapsed;
            SendMessageW(g.progress,PBM_SETPOS,static_cast<int>(std::clamp(progress*100/(g.trackWallProgress?g.trackWallSeconds:g.seconds),0.0,100.0)),0);
            wchar_t msg[256];
            const int target=g.trackWallProgress?g.trackWallSeconds:g.seconds;
            swprintf(msg,256,L"Video %.1fs | Session %.1fs / %ds | %ls | Ctrl+Shift+R saves",elapsed,session,target,g.faceContinuous?L"Audio continuous":(g.faceHasAudio?L"Audio synced":L"Audio off"));
            if(g.trackDiagnostics&&!g.trackOverlay){wchar_t summary[320];swprintf(summary,320,L"%ls | targets %d/%d | score %d%% | %dms",msg,g.trackMatched.load(),g.trackTotal.load(),g.trackScore.load(),g.trackMs.load());txt(g.detail,summary);}else txt(g.detail,msg);
            if(g.trackOverlay){wchar_t diag[384];swprintf(diag,384,L"Targets %d/%d | score %d%% | rival %d%% | conf %d%%\nAI %d ms | %ls | input %d px | fallbacks %d\nCaptured %d | dropped %d | missed %d | queue %d | age %d ms",g.trackMatched.load(),g.trackTotal.load(),g.trackScore.load(),g.trackRival.load(),g.trackConfidence.load(),g.trackMs.load(),g.trackBackend.load()?L"OpenCL":L"CPU",g.trackSide.load(),g.trackFallback.load(),g.trackCaptured.load(),g.trackDropped.load(),g.trackMissed.load(),g.trackQueue.load(),g.trackAge.load());txt(g.trackOverlay,diag);}
        }else if(wp==TIMER&&g.busy&&g.phaseRecording){
            auto elapsed=std::min<double>((GetTickCount64()-g.phaseStart)/1000.0,g.seconds);
            SendMessageW(g.progress,PBM_SETPOS,static_cast<int>(elapsed*100/g.seconds),0);
            wchar_t msg[120];swprintf(msg,120,L"%.1f / %d seconds · Ctrl+Shift+R cancels",elapsed,g.seconds);txt(g.detail,msg);
        }else if(wp==TIMER&&g.busy&&g.phaseProcessing){
            const int percent=g.processingPercent.load();
            SendMessageW(g.progress,PBM_SETPOS,percent,0);
            txt(g.detail,std::to_wstring(percent)+L"% encoded · Ctrl+Shift+R cancels");
        }return 0;
        case WM_DONE:{
            std::unique_ptr<Result> p(reinterpret_cast<Result*>(lp));SetWindowTextW(w,APP);finish(*p);return 0;
        }
        case WM_AUDIO:{
            std::unique_ptr<AudioResult> p(reinterpret_cast<AudioResult*>(lp));if(g.worker.joinable())g.worker.join();g.scanning=false;
            auto previousDevice=wtext(g.audio);g.restoringSettings=true;
            SendMessageW(g.audio,CB_RESETCONTENT,0,0);comboAdd(g.audio,L"Select or type a device");
            int match=0;
            for(size_t i=0;i<p->devices.size();++i){
                const auto& device=p->devices[i];comboAdd(g.audio,device);
                if(device==previousDevice)match=static_cast<int>(i+1);
            }
            setSelection(g.audio,match);
            if(match==0&&!previousDevice.empty()&&previousDevice!=L"Select or type a device")txt(g.audio,previousDevice);
            g.restoringSettings=false;
            EnableWindow(g.start,TRUE);EnableWindow(g.audioMode,TRUE);updateAudioControls();status(p->message);
            if(g.closing) { DestroyWindow(w); }
            return 0;
        }
        case WM_DISPLAYCHANGE:if(g.busy&&g.nativeActive&&!g.phaseProcessing){g.stopped=true;status(L"Display layout changed; canceling capture safely.");}return 0;
        case WM_QUERYENDSESSION:persistPreferences();return TRUE;
        case WM_ENDSESSION:if(wp)persistPreferences();return 0;
        case WM_CLOSE:
            if(!persistPreferences()){
                auto msg=L"Your latest settings could not be saved.\n"+g.settingsErrorText+L"\n\nClose anyway?";
                if(MessageBoxW(w,msg.c_str(),APP,MB_YESNO|MB_ICONWARNING)!=IDYES)return 0;
            }
            if(g.busy||g.scanning){
                if(MessageBoxW(w,g.scanning?L"Close after the audio scan finishes?":L"Cancel the recording and close?",APP,MB_YESNO|MB_ICONQUESTION)==IDYES){g.closing=true;if(g.busy)cancelRecording();}
                return 0;
            }
            DestroyWindow(w);return 0;
        case WM_DESTROY:
            stopAnnotations();UnregisterHotKey(w,HOTKEY);KillTimer(w,TIMER);KillTimer(w,SETTINGS_TIMER);g.regionSelector.cancel();g.armedJob.reset();g.armedGrabber.reset();
            if(g.worker.joinable()){g.stopped=true;g.worker.join();}
            for(auto f:{g.font,g.heading,g.smallFont,g.section}) { if(f) { DeleteObject(f); } }
            if(g.bg) { DeleteObject(g.bg); }
            if(g.panel) { DeleteObject(g.panel); }
            if(g.headerBrush) { DeleteObject(g.headerBrush); }
            PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,wp,lp);
}

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show){
    using SetDpiContext=BOOL(WINAPI*)(HANDLE);
    // Preserve dynamic DPI API lookup without GCC's incompatible-function-pointer cast.
    const FARPROC rawDpi=GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext");
    SetDpiContext dpi=nullptr;
    static_assert(sizeof(dpi)==sizeof(rawDpi),"Unexpected Windows function-pointer size.");
    if(rawDpi) { std::memcpy(&dpi,&rawDpi,sizeof(dpi)); }
    if(!dpi||!dpi(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4))))SetProcessDPIAware();
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_PROGRESS_CLASS|ICC_STANDARD_CLASSES};InitCommonControlsEx(&ic);
    WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=mainProc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(IDI_GEO_CAPTURE));if(!wc.hIcon)wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wc.hIconSm=wc.hIcon;wc.lpszClassName=L"GeoInstantCaptureMain";
    if(!RegisterClassExW(&wc))return 1;
    if(!geo::region::WindowsRegionSelector::registerClass(inst))return 1;
    RECT r{0,0,910,684};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;AdjustWindowRectEx(&r,style,FALSE,0);
    HWND w=CreateWindowExW(0,wc.lpszClassName,APP,style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);
    if(!w){MessageBoxW(nullptr,L"Unable to create application window.",APP,MB_OK|MB_ICONERROR);CoUninitialize();return 1;}
    ShowWindow(w,show);UpdateWindow(w);
    MSG m{};while(GetMessageW(&m,nullptr,0,0)>0){if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}
    CoUninitialize();return static_cast<int>(m.wParam);
}
