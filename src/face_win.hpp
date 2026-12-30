#pragma once
#include "face_api.hpp"
#include "tracking_core.hpp"
#include <windows.h>
#include <windowsx.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <memory>

namespace geo::face {
class Engine {
    HMODULE dll_=nullptr;
    DLL_DIRECTORY_COOKIE dir_=nullptr;
    void* state_=nullptr;
    GeoFaceCreate create_=nullptr;GeoFaceDestroy destroy_=nullptr;
    GeoFaceDetect detect_=nullptr;GeoFaceSelect select_=nullptr;GeoFaceMatch match_=nullptr;GeoFaceError error_=nullptr;
    GeoTrackConfigure configure_=nullptr;GeoTrackSelect multi_=nullptr;GeoTrackObjects objects_=nullptr;GeoTrackMatch track_=nullptr;GeoTrackProfile profile_=nullptr;
    GeoTrackPerformanceConfig performance_=nullptr;GeoTrackWarmupFn warmup_=nullptr;GeoTrackMatch154 timestampTrack_=nullptr;
    template<class T> T symbol(const char* n){
        auto p=GetProcAddress(dll_,n);if(!p)throw std::runtime_error("Face engine DLL ABI mismatch. Rebuild the face engine.");
        return reinterpret_cast<T>(p);
    }
    void clear()noexcept{if(state_&&destroy_)destroy_(state_);if(dll_)FreeLibrary(dll_);if(dir_)RemoveDllDirectory(dir_);}
    std::runtime_error failure()const{return std::runtime_error(error_?error_():"Face engine error.");}
public:
    explicit Engine(const std::filesystem::path& dist,const geo::tracking::Options& opts={}){
        try{
            auto dll=dist/L"GeoFaceEngine.dll",models=dist.parent_path()/L"face_models";
            if(!std::filesystem::is_regular_file(dll))throw std::runtime_error("Face engine not installed. Run Install_Face_Tracking.cmd then Build_Face_Engine.cmd.");
            std::ifstream marker(dist/L"face_runtime_path.txt"); std::string root;std::getline(marker,root);
            if(!root.empty()&&root.back()=='\r')root.pop_back();
            if(!root.empty()){auto path=std::filesystem::path(root);if(path.is_absolute()&&std::filesystem::is_directory(path))dir_=AddDllDirectory(path.c_str());}
            dll_=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
            if(!dll_)throw std::runtime_error("Face engine dependencies missing (Windows error "+std::to_string(GetLastError())+"). Re-run Build_Face_Engine.cmd.");
            create_=symbol<GeoFaceCreate>("geo_face_create");destroy_=symbol<GeoFaceDestroy>("geo_face_destroy");
            detect_=symbol<GeoFaceDetect>("geo_face_detect");select_=symbol<GeoFaceSelect>("geo_face_select");
            match_=symbol<GeoFaceMatch>("geo_face_match");error_=symbol<GeoFaceError>("geo_face_error");
            auto d=models/L"face_detection_yunet_2023mar.onnx",r=models/L"face_recognition_sface_2021dec.onnx";
            configure_=symbol<GeoTrackConfigure>("geo_track_configure");multi_=symbol<GeoTrackSelect>("geo_track_select");
            objects_=symbol<GeoTrackObjects>("geo_track_objects");track_=symbol<GeoTrackMatch>("geo_track_match");profile_=symbol<GeoTrackProfile>("geo_track_profile");
            performance_=symbol<GeoTrackPerformanceConfig>("geo_track_performance_v154");
            warmup_=symbol<GeoTrackWarmupFn>("geo_track_warmup_v154");
            timestampTrack_=symbol<GeoTrackMatch154>("geo_track_match_v154");
            if(!opts.kind&&(!std::filesystem::is_regular_file(d)||!std::filesystem::is_regular_file(r)))throw std::runtime_error("Face models missing. Run Install_Face_Tracking.cmd.");
            state_=opts.kind?create_(nullptr,nullptr):create_(d.string().c_str(),r.string().c_str());if(!state_)throw failure();
            GeoTrackConfig c{opts.confidence,opts.similarity,opts.minSize,opts.objectScore,opts.multiAngle,opts.reacquire,opts.adaptive,opts.interval,opts.occlusion,opts.lostMs,opts.maxSide};
            if(configure_(state_,&c)!=1)throw failure();
            GeoTrackPerformance perf{opts.backend,opts.margin,geo::tracking::captureFps(opts)};
            if(performance_(state_,&perf)!=1)throw failure();
        }catch(...){clear();throw;}
    }
    ~Engine(){clear();}
    Engine(const Engine&)=delete;Engine& operator=(const Engine&)=delete;
    std::vector<GeoFaceBox> detect(const std::vector<uint32_t>& p,int w,int h){
        std::vector<GeoFaceBox> b(100);int n=detect_(state_,p.data(),w,h,b.data(),int(b.size()));
        if(n<0||n>int(b.size()))throw failure();
        b.resize(n);return b;
    }
    void select(int i){if(select_(state_,i)!=1)throw failure();}
    void selectMany(const std::vector<int>& i){if(multi_(state_,i.data(),int(i.size()))!=1)throw failure();}
    void selectObjects(const std::vector<uint32_t>& p,int w,int h,const std::vector<GeoFaceBox>& b){if(objects_(state_,p.data(),w,h,b.data(),int(b.size()))!=1)throw failure();}
    GeoTrackResult track(const std::vector<uint32_t>& p,int w,int h,bool force){GeoTrackResult r{};if(track_(state_,p.data(),w,h,force,&r)!=1)throw failure();return r;}
    GeoTrackWarmup warmup(){GeoTrackWarmup r{};if(warmup_(state_,&r)!=1)throw failure();return r;}
    GeoTrackResult154 trackTimestamp(const std::vector<uint32_t>& p,int w,int h,bool force,int64_t sourceMs){GeoTrackResult154 r{};if(timestampTrack_(state_,p.data(),w,h,force,sourceMs,&r)!=1)throw failure();return r;}
    void saveProfile(const std::filesystem::path& path){
        int n=profile_(state_,1,nullptr,0);if(n<=0||n>4*1024*1024)throw failure();
        std::vector<char> data(n);if(profile_(state_,1,data.data(),n)!=n)throw failure();
        std::filesystem::create_directories(path.parent_path());auto temp=path;temp+=L".tmp";
        std::ofstream f(temp,std::ios::binary|std::ios::trunc);f.write(data.data(),n);f.close();
        if(!f||!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot save target profile.");
    }
    void loadProfile(const std::filesystem::path& path){
        auto n=std::filesystem::file_size(path);if(!n||n>4*1024*1024)throw std::runtime_error("Invalid target profile size.");
        std::vector<char> data(static_cast<size_t>(n));std::ifstream f(path,std::ios::binary);f.read(data.data(),data.size());
        if(!f||profile_(state_,0,data.data(),int(n))!=1)throw failure();
    }
    bool match(const std::vector<uint32_t>& p,int w,int h){int n=match_(state_,p.data(),w,h);if(n<0)throw failure();return n==1;}
};
struct Picker {
    const std::vector<uint32_t>& pixels; const std::vector<GeoFaceBox>& boxes;
    int w,h,chosen=-1;bool done=false;RECT image{};
    bool object=false,multi=false,confirmed=false,drag=false;POINT start{},end{};
    std::vector<int> selected;std::vector<GeoFaceBox> objects;
    POINT source(POINT p)const{return {std::clamp<LONG>((p.x-image.left)*w/std::max(1L,image.right-image.left),0,w),std::clamp<LONG>((p.y-image.top)*h/std::max(1L,image.bottom-image.top),0,h)};}
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
        auto* p=reinterpret_cast<Picker*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(msg==WM_NCCREATE){p=static_cast<Picker*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));}
        if(!p)return DefWindowProcW(hwnd,msg,wp,lp);
        switch(msg){
            case WM_PAINT:{
                PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);RECT rc{};GetClientRect(hwnd,&rc);
                FillRect(dc,&rc,reinterpret_cast<HBRUSH>(COLOR_WINDOW+1));
                SetBkMode(dc,TRANSPARENT);RECT title{12,8,rc.right-12,38};
                DrawTextW(dc,p->object?L"Drag object box(es). Enter confirms; Backspace undoes; Esc cancels.":(p->multi?L"Click faces to toggle (max 8). Enter confirms; Esc cancels.":L"Click ONE target face to start. Esc cancels."),-1,&title,DT_SINGLELINE|DT_VCENTER);
                double s=std::min(double(std::max(1L,rc.right-24))/p->w,double(std::max(1L,rc.bottom-52))/p->h);
                int iw=std::max(1,int(p->w*s)),ih=std::max(1,int(p->h*s));int x=(rc.right-iw)/2,y=40;
                p->image={x,y,x+iw,y+ih};
                BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=p->w;bi.bmiHeader.biHeight=-p->h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
                StretchDIBits(dc,x,y,iw,ih,0,0,p->w,p->h,p->pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
                HPEN pen=CreatePen(PS_SOLID,3,RGB(27,255,100));auto oldPen=SelectObject(dc,pen);auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
                auto draw=[&](GeoFaceBox b){Rectangle(dc,x+b.x*iw/p->w,y+b.y*ih/p->h,x+(b.x+b.w)*iw/p->w,y+(b.y+b.h)*ih/p->h);};
                for(auto b:p->boxes)draw(b);
                HPEN selectedPen=CreatePen(PS_SOLID,4,RGB(255,183,30));SelectObject(dc,selectedPen);
                for(auto i:p->selected)draw(p->boxes[i]);for(auto b:p->objects)draw(b);
                if(p->drag)Rectangle(dc,std::min(p->start.x,p->end.x),std::min(p->start.y,p->end.y),std::max(p->start.x,p->end.x),std::max(p->start.y,p->end.y));
                SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);DeleteObject(selectedPen);EndPaint(hwnd,&ps);return 0;
            }
            case WM_LBUTTONDOWN:if(p->object&&PtInRect(&p->image,POINT{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)})){p->start=p->end={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};p->drag=true;SetCapture(hwnd);return 0;}break;
            case WM_MOUSEMOVE:if(p->drag){p->end={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};InvalidateRect(hwnd,nullptr,FALSE);return 0;}break;
            case WM_LBUTTONUP:{
                if(p->object){if(p->drag){p->drag=false;ReleaseCapture();auto a=p->source(p->start),b=p->source({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
                    GeoFaceBox q{int(std::min(a.x,b.x)),int(std::min(a.y,b.y)),int(std::abs(a.x-b.x)),int(std::abs(a.y-b.y))};
                    if(q.w>=16&&q.h>=16){if(!p->multi)p->objects.clear();if(p->objects.size()<8)p->objects.push_back(q);}
                    InvalidateRect(hwnd,nullptr,FALSE);}return 0;}
                int ix=GET_X_LPARAM(lp),iy=GET_Y_LPARAM(lp);
                if(!PtInRect(&p->image,POINT{ix,iy}))return 0;
                int x=(ix-p->image.left)*p->w/(p->image.right-p->image.left),y=(iy-p->image.top)*p->h/(p->image.bottom-p->image.top);
                int selected=-1;int64_t smallest=INT64_MAX;
                for(int i=0;i<int(p->boxes.size());++i){auto b=p->boxes[i];if(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h&&int64_t(b.w)*b.h<smallest){selected=i;smallest=int64_t(b.w)*b.h;}}
                if(selected>=0){if(!p->multi){p->chosen=selected;p->selected={selected};p->confirmed=true;DestroyWindow(hwnd);}
                    else{auto i=std::find(p->selected.begin(),p->selected.end(),selected);if(i!=p->selected.end())p->selected.erase(i);else if(p->selected.size()<8)p->selected.push_back(selected);InvalidateRect(hwnd,nullptr,FALSE);}}return 0;
            }
            case WM_KEYDOWN:if(wp==VK_ESCAPE){DestroyWindow(hwnd);return 0;}
                if(wp==VK_RETURN&&(!p->objects.empty()||!p->selected.empty())){p->confirmed=true;DestroyWindow(hwnd);return 0;}
                if(wp==VK_BACK&&p->object&&!p->objects.empty()){p->objects.pop_back();InvalidateRect(hwnd,nullptr,FALSE);return 0;}break;
            case WM_CLOSE:DestroyWindow(hwnd);return 0;
            case WM_DESTROY:p->done=true;return 0;
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
};
struct Selection {std::vector<int> faces;std::vector<GeoFaceBox> objects;};
inline Selection pickTargets(HWND owner,const std::vector<uint32_t>& pixels,int w,int h,const std::vector<GeoFaceBox>& boxes,bool object,bool multi){
    if(boxes.empty()&&!object)return {};
    Picker p{pixels,boxes,w,h};p.object=object;p.multi=multi;
    const wchar_t* cls=L"GeoFaceTargetPicker150";WNDCLASSW wc{};wc.lpfnWndProc=Picker::proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=cls;wc.hCursor=LoadCursorW(nullptr,IDC_CROSS);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Cannot register face picker.");
    RECT wa{};SystemParametersInfoW(SPI_GETWORKAREA,0,&wa,0);
    int ww=std::min(1100L,wa.right-wa.left),hh=std::min(750L,wa.bottom-wa.top);
    HWND hwnd=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,cls,L"Select tracking targets",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME,wa.left+(wa.right-wa.left-ww)/2,wa.top+(wa.bottom-wa.top-hh)/2,ww,hh,nullptr,nullptr,wc.hInstance,&p);
    if(!hwnd)throw std::runtime_error("Cannot open face picker.");
    EnableWindow(owner,FALSE);ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);UpdateWindow(hwnd);
    MSG m{};while(!p.done){int r=GetMessageW(&m,nullptr,0,0);if(r<=0){if(IsWindow(hwnd))DestroyWindow(hwnd);if(r==0)PostQuitMessage(static_cast<int>(m.wParam));break;}TranslateMessage(&m);DispatchMessageW(&m);}
    EnableWindow(owner,TRUE);return p.confirmed?Selection{std::move(p.selected),std::move(p.objects)}:Selection{};
}
}
