#pragma once
// Native Win32 layered overlay. Include after windows.h/windowsx.h.
#include "annotation_core.hpp"
#include <functional>
#include <string>
#include <stdexcept>
#include <utility>

namespace geo::ink {
class Layer {
    HDC dc_=nullptr;HBITMAP bitmap_=nullptr;HGDIOBJ old_=nullptr;
    uint32_t* pixels_=nullptr;int width_=0,height_=0;
    int x_=0,y_=0;bool shown_=false;
public:
    HWND hwnd=nullptr;
    Layer()=default;Layer(const Layer&)=delete;Layer& operator=(const Layer&)=delete;
    ~Layer(){destroy();}
    void create(const wchar_t* windowClass,void* controller,int width,int height){
        if(width<1||height<1||width>32767||height>32767||uint64_t(width)*height>28000000ull)
            throw std::runtime_error("Annotation surface is too large. Select a smaller capture region.");
        width_=width;height_=height;
        hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
            windowClass,L"",WS_POPUP,0,0,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),controller);
        if(!hwnd)throw std::runtime_error("Cannot create the annotation overlay window.");
        dc_=CreateCompatibleDC(nullptr);
        if(!dc_)throw std::runtime_error("Cannot allocate annotation memory DC.");
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=width;
        info.bmiHeader.biHeight=-height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        void* data=nullptr;bitmap_=CreateDIBSection(dc_,&info,DIB_RGB_COLORS,&data,nullptr,0);
        if(!bitmap_||!data)throw std::runtime_error("Cannot allocate annotation pixels.");
        old_=SelectObject(dc_,bitmap_);if(!old_||old_==HGDI_ERROR)throw std::runtime_error("Cannot select annotation bitmap.");pixels_=static_cast<uint32_t*>(data);
        raster().clear();
    }
    Raster raster(){return Raster(pixels_,width_,height_);}
    bool present(int x,int y){
        if(!hwnd||!dc_)return false;
        POINT dest{x,y},origin{0,0};SIZE size{width_,height_};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(hwnd,nullptr,&dest,&size,dc_,&origin,0,&blend,ULW_ALPHA))return false;
        x_=x;y_=y;
        if(!shown_){ShowWindow(hwnd,SW_SHOWNOACTIVATE);shown_=true;}
        return true;
    }
    bool move(int x,int y){
        if(!shown_)return present(x,y);
        if(x==x_&&y==y_)return true;
        if(!SetWindowPos(hwnd,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE))return false;
        x_=x;y_=y;return true;
    }
    void input(bool enable){
        if(!hwnd)return;
        LONG_PTR ex=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
        ex=enable?(ex&~static_cast<LONG_PTR>(WS_EX_TRANSPARENT)):(ex|WS_EX_TRANSPARENT);
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,ex);
        SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    }
    void hide(){if(shown_&&hwnd)ShowWindow(hwnd,SW_HIDE);shown_=false;}
    void destroy(){
        if(hwnd){DestroyWindow(hwnd);hwnd=nullptr;}
        if(dc_&&old_&&old_!=HGDI_ERROR)SelectObject(dc_,old_);
        if(bitmap_)DeleteObject(bitmap_);
        if(dc_)DeleteDC(dc_);
        dc_=nullptr;bitmap_=nullptr;old_=nullptr;pixels_=nullptr;shown_=false;
    }
};

class WindowsAnnotations {
    static constexpr int hotBase=2200;
    enum Hot { HotHalo=hotBase,HotDraw,HotMouse,HotUndo,HotClear,HotToolbar,HotPen,HotArrow,HotBox,HotEllipse,HotMarker };
    enum Control { Mouse=300,Pen,Arrow,Box,Ellipse,Marker,Undo,Clear,Hide,ColorSelect,WidthSelect,Halo,Clicks,RadiusSelect };
    static constexpr int haloSize=124,clickSize=128;
    static constexpr wchar_t overlayClass[]=L"GeoAnnotationLayer_v120";
    static constexpr wchar_t toolbarClass[]=L"GeoAnnotationToolbar_v120";
    HWND owner_=nullptr,toolbar_=nullptr,toolbarStatus_=nullptr,haloCheck_=nullptr,clickCheck_=nullptr,colorSelect_=nullptr,widthSelect_=nullptr,radiusSelect_=nullptr,hideButton_=nullptr;
    HFONT font_=nullptr;
    Layer ink_,halo_,click_;
    Options options_{};
    Scene scene_;
    RECT bounds_{};
    bool active_=false,drawMode_=false,sceneDirty_=false,haloDirty_=true,clickActive_=false,previousLeft_=false,previousRight_=false,toolbarToggleRegistered_=false;
    POINT clickPosition_{};
    ULONGLONG clickStart_=0;
    Color clickColor_{};
    std::vector<int> registered_;
    std::function<void(const Options&)> changed_;
    static WindowsAnnotations* instance(HWND hwnd,UINT msg,LPARAM lp){
        if(msg==WM_NCCREATE){
            auto cs=reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }
        return reinterpret_cast<WindowsAnnotations*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    }
    static LRESULT CALLBACK overlayProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
        auto self=instance(hwnd,msg,lp);
        if(!self){
            if(msg==WM_NCHITTEST)return HTTRANSPARENT;
            if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
            return DefWindowProcW(hwnd,msg,wp,lp);
        }
        try{
            if(msg==WM_NCHITTEST)return self->active_&&self->ink_.hwnd==hwnd&&self->drawMode_?HTCLIENT:HTTRANSPARENT;
            if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
            if(self->ink_.hwnd==hwnd&&self->active_){
                Point p{double(std::clamp<int>(GET_X_LPARAM(lp),0,self->bounds_.right-self->bounds_.left-1)),
                        double(std::clamp<int>(GET_Y_LPARAM(lp),0,self->bounds_.bottom-self->bounds_.top-1))};
                switch(msg){
                    case WM_SETCURSOR:if(self->drawMode_){SetCursor(LoadCursorW(nullptr,IDC_CROSS));return TRUE;}break;
                    case WM_LBUTTONDOWN:
                        if(self->drawMode_){
                            self->scene_.begin(static_cast<Tool>(self->options_.tool),palette[self->options_.color],widths[self->options_.width],p);
                            SetCapture(hwnd);self->sceneDirty_=true;
                        }return 0;
                    case WM_MOUSEMOVE:if(self->scene_.drawing){self->scene_.extend(p);self->sceneDirty_=true;}return 0;
                    case WM_LBUTTONUP:
                        if(self->scene_.drawing){self->scene_.extend(p);self->scene_.commit();self->sceneDirty_=true;}
                        if(GetCapture()==hwnd){ReleaseCapture();}
                        return 0;
                    case WM_CAPTURECHANGED:
                        if(self->scene_.drawing){self->scene_.commit();self->sceneDirty_=true;}return 0;
                    case WM_RBUTTONDOWN:self->setDrawing(false);return 0;
                    case WM_ERASEBKGND:return 1;
                }
            }
        }catch(...){self->scene_.cancel();self->drawMode_=false;self->ink_.input(false);self->sceneDirty_=true;}
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    static LRESULT CALLBACK toolbarProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
        auto self=instance(hwnd,msg,lp);
        if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
        if(msg==WM_CLOSE){if(self->toolbarToggleRegistered_)self->setToolbar(false);else self->setDrawing(false);return 0;}
        if(msg==WM_COMMAND){
            try{self->toolbarCommand(LOWORD(wp),HIWORD(wp));}catch(...){}
            return 0;
        }
        if(msg==WM_CTLCOLORSTATIC){
            auto dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,RGB(27,42,66));SetBkColor(dc,GetSysColor(COLOR_BTNFACE));return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    static void registerClasses(){
        HINSTANCE inst=GetModuleHandleW(nullptr);
        auto add=[&](const wchar_t* name,WNDPROC proc,HBRUSH brush){
            WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=name;
            wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=brush;
            if(!RegisterClassExW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Cannot register annotation window class.");
        };
        add(overlayClass,overlayProc,nullptr);add(toolbarClass,toolbarProc,GetSysColorBrush(COLOR_BTNFACE));
    }
    HWND child(const wchar_t* cls,const wchar_t* title,DWORD style,int x,int y,int w,int h,int id){
        auto c=CreateWindowExW(0,cls,title,WS_CHILD|WS_VISIBLE|style,x,y,w,h,toolbar_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!c)throw std::runtime_error("Cannot create annotation toolbar control.");
        SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font_),TRUE);return c;
    }
    HWND button(const wchar_t* title,int id,int x,int width){
        return child(L"BUTTON",title,WS_TABSTOP|BS_PUSHBUTTON,x,7,width,29,id);
    }
    HWND combo(const wchar_t* title,int id,int x,int width,const std::vector<const wchar_t*>& items,int selection){
        child(L"STATIC",title,SS_LEFT,x,44,48,22,0);
        auto c=child(L"COMBOBOX",L"",WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST,x+48,41,width,200,id);
        for(auto item:items)SendMessageW(c,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(item));
        SendMessageW(c,CB_SETCURSEL,selection,0);return c;
    }
    void createToolbar(){
        DWORD style=WS_POPUP|WS_CAPTION|WS_SYSMENU;
        DWORD ex=WS_EX_TOPMOST|WS_EX_TOOLWINDOW;
        RECT rc{0,0,746,102};AdjustWindowRectEx(&rc,style,FALSE,ex);
        int width=rc.right-rc.left,height=rc.bottom-rc.top;
        MONITORINFO mi{};mi.cbSize=sizeof(mi);RECT work=bounds_;
        if(GetMonitorInfoW(MonitorFromRect(&bounds_,MONITOR_DEFAULTTONEAREST),&mi))work=mi.rcWork;
        int x=std::max<int>(work.left,std::min<int>(bounds_.left+12,work.right-width));
        int y=std::max<int>(work.top,std::min<int>(bounds_.top+12,work.bottom-height));
        // Prefer an area just above or below the selected recording region, if it fits.
        if(bounds_.top-height-8>=work.top)y=bounds_.top-height-8;
        else if(bounds_.bottom+height+8<=work.bottom)y=bounds_.bottom+8;
        toolbar_=CreateWindowExW(ex,toolbarClass,L"Geo screen annotation  •  Ctrl+Shift+T: show/hide",style,x,y,width,height,
            nullptr,nullptr,GetModuleHandleW(nullptr),this);
        if(!toolbar_)throw std::runtime_error("Cannot create annotation toolbar.");
        button(L"Mouse",Mouse,8,75);button(L"Pen",Pen,89,65);button(L"Arrow",Arrow,160,72);
        button(L"Box",Box,238,65);button(L"Ellipse",Ellipse,309,76);button(L"Marker",Marker,391,76);
        button(L"Undo",Undo,473,72);button(L"Clear",Clear,551,72);hideButton_=button(L"Hide",Hide,629,108);
        colorSelect_=combo(L"Color",ColorSelect,8,103,{L"Yellow",L"Red",L"Cyan",L"Green",L"White",L"Blue",L"Black"},options_.color);
        widthSelect_=combo(L"Width",WidthSelect,167,94,{L"3 px",L"6 px",L"10 px",L"15 px",L"22 px"},options_.width);
        radiusSelect_=combo(L"Halo",RadiusSelect,317,87,{L"16 px",L"24 px",L"36 px",L"48 px"},options_.radius<=16?0:options_.radius<=24?1:options_.radius<=36?2:3);
        haloCheck_=child(L"BUTTON",L"Cursor halo",WS_TABSTOP|BS_AUTOCHECKBOX,459,41,126,25,Halo);
        clickCheck_=child(L"BUTTON",L"Click rings",WS_TABSTOP|BS_AUTOCHECKBOX,592,41,142,25,Clicks);
        toolbarStatus_=child(L"STATIC",L"",SS_LEFT,8,76,727,21,0);
        syncToolbar();EnableWindow(hideButton_,toolbarToggleRegistered_);
    }
    void syncToolbar(){
        if(!toolbar_)return;
        if(haloCheck_)SendMessageW(haloCheck_,BM_SETCHECK,options_.halo?BST_CHECKED:BST_UNCHECKED,0);
        if(clickCheck_)SendMessageW(clickCheck_,BM_SETCHECK,options_.clicks?BST_CHECKED:BST_UNCHECKED,0);
        if(colorSelect_)SendMessageW(colorSelect_,CB_SETCURSEL,options_.color,0);
        if(widthSelect_)SendMessageW(widthSelect_,CB_SETCURSEL,options_.width,0);
        if(radiusSelect_)SendMessageW(radiusSelect_,CB_SETCURSEL,options_.radius<=16?0:options_.radius<=24?1:options_.radius<=36?2:3,0);
        if(toolbarStatus_){
            std::wstring status=drawMode_?std::wstring(L"Drawing: ")+toolNames[options_.tool]+L"  •  Right-click or Ctrl+Shift+M to return to Mouse":
                L"Mouse mode  •  Click through to your apps  •  Ctrl+Shift+D starts drawing";
            if(registered_.size()<11)status+=L"  •  Some shortcut conflicts";
            SetWindowTextW(toolbarStatus_,status.c_str());
        }
    }
    void notify(){syncToolbar();if(changed_)changed_(options_);}
    void renderScene(){
        if(!active_)return;
        sceneDirty_=false;
        if(!drawMode_&&scene_.history.empty()&&!scene_.drawing){ink_.hide();return;}
        ink_.raster().render(scene_,drawMode_);
        if(!ink_.present(bounds_.left,bounds_.top))throw std::runtime_error("Cannot display annotation overlay.");
        // Showing the canvas for the first time must not cover its own toolbar.
        if(toolbar_&&IsWindowVisible(toolbar_))SetWindowPos(toolbar_,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    }
    void setDrawing(bool on){
        if(!active_)return;
        if(scene_.drawing)scene_.commit();
        if(GetCapture()==ink_.hwnd)ReleaseCapture();
        drawMode_=on;ink_.input(on);sceneDirty_=true;renderScene();syncToolbar();
    }
    void pickTool(int tool){
        options_.tool=std::clamp(tool,0,4);notify();setDrawing(true);
    }
    void setToolbar(bool visible){
        if(!toolbar_)return;
        if(!visible&&!toolbarToggleRegistered_)return;
        options_.toolbar=visible;
        if(visible){ShowWindow(toolbar_,SW_SHOWNOACTIVATE);SetWindowPos(toolbar_,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);}
        else ShowWindow(toolbar_,SW_HIDE);
        notify();
    }
    void setHalo(bool value){options_.halo=value;haloDirty_=true;if(!value)halo_.hide();notify();}
    void setClicks(bool value){options_.clicks=value;if(!value){click_.hide();clickActive_=false;}notify();}
    void undo(){
        scene_.undo();if(GetCapture()==ink_.hwnd)ReleaseCapture();sceneDirty_=true;renderScene();
    }
    void clear(){
        scene_.clear();if(GetCapture()==ink_.hwnd)ReleaseCapture();sceneDirty_=true;renderScene();
    }
    void toolbarCommand(int id,int code){
        if(!active_)return;
        if(code==BN_CLICKED){
            switch(id){
                case Mouse:setDrawing(false);return;
                case Pen:case Arrow:case Box:case Ellipse:case Marker:pickTool(id-Pen);return;
                case Undo:undo();return;case Clear:clear();return;case Hide:setToolbar(false);return;
                case Halo:setHalo(SendMessageW(haloCheck_,BM_GETCHECK,0,0)==BST_CHECKED);return;
                case Clicks:setClicks(SendMessageW(clickCheck_,BM_GETCHECK,0,0)==BST_CHECKED);return;
            }
        }
        if(code==CBN_SELCHANGE){
            if(id==ColorSelect){int n=static_cast<int>(SendMessageW(colorSelect_,CB_GETCURSEL,0,0));if(n>=0&&n<7){options_.color=n;haloDirty_=true;notify();}}
            if(id==WidthSelect){int n=static_cast<int>(SendMessageW(widthSelect_,CB_GETCURSEL,0,0));if(n>=0&&n<5){options_.width=n;notify();}}
            if(id==RadiusSelect){int n=static_cast<int>(SendMessageW(radiusSelect_,CB_GETCURSEL,0,0));constexpr int sizes[]={16,24,36,48};if(n>=0&&n<4){options_.radius=sizes[n];haloDirty_=true;notify();}}
        }
    }
    void registerHotkeys(){
        const std::pair<int,UINT> keys[]={{HotHalo,'H'},{HotDraw,'D'},{HotMouse,'M'},{HotUndo,'Z'},{HotClear,'X'},{HotToolbar,'T'},
            {HotPen,'1'},{HotArrow,'2'},{HotBox,'3'},{HotEllipse,'4'},{HotMarker,'5'}};
        for(auto [id,key]:keys)if(RegisterHotKey(owner_,id,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,key)){
            registered_.push_back(id);if(id==HotToolbar)toolbarToggleRegistered_=true;
        }
    }
    bool inBounds(POINT p)const{return p.x>=bounds_.left&&p.x<bounds_.right&&p.y>=bounds_.top&&p.y<bounds_.bottom;}
    void renderHalo(POINT p){
        auto r=halo_.raster();r.clear();Point center{haloSize/2.0,haloSize/2.0};
        Color c=palette[options_.color];auto fill=c;fill.a=42;r.disk(center,options_.radius,fill);
        r.ring(center,options_.radius+1,4,{15,28,48,160});c.a=242;r.ring(center,options_.radius,3,c);
        if(!halo_.present(p.x-haloSize/2,p.y-haloSize/2))throw std::runtime_error("Cannot display cursor highlight.");
        haloDirty_=false;
    }
public:
    WindowsAnnotations()=default;WindowsAnnotations(const WindowsAnnotations&)=delete;WindowsAnnotations& operator=(const WindowsAnnotations&)=delete;
    ~WindowsAnnotations(){stop();}
    bool active()const{return active_;}
    void start(HWND owner,RECT bounds,Options options,HFONT font,std::function<void(const Options&)> changed){
        stop();options_=normalized(options);if(!options_.enabled)return;
        owner_=owner;bounds_=bounds;font_=font;changed_=std::move(changed);registerClasses();
        try{
            ink_.create(overlayClass,this,bounds.right-bounds.left,bounds.bottom-bounds.top);
            halo_.create(overlayClass,nullptr,haloSize,haloSize);click_.create(overlayClass,nullptr,clickSize,clickSize);
            active_=true;drawMode_=false;haloDirty_=true;sceneDirty_=true;
            previousLeft_=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;previousRight_=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
            registerHotkeys();createToolbar();
            if(options_.toolbar||!toolbarToggleRegistered_)ShowWindow(toolbar_,SW_SHOWNOACTIVATE);
            renderScene();tick();
        }catch(...){stop();throw;}
    }
    bool hotkey(int id){
        if(!active_||std::find(registered_.begin(),registered_.end(),id)==registered_.end())return false;
        switch(id){
            case HotHalo:setHalo(!options_.halo);break;
            case HotDraw:setDrawing(!drawMode_);break;
            case HotMouse:setDrawing(false);break;
            case HotUndo:undo();break;case HotClear:clear();break;
            case HotToolbar:setToolbar(!IsWindowVisible(toolbar_));break;
            case HotPen:case HotArrow:case HotBox:case HotEllipse:case HotMarker:pickTool(id-HotPen);break;
        }
        return true;
    }
    size_t registeredCount()const{return registered_.size();}
    void tick(){
        if(!active_)return;
        if(sceneDirty_)renderScene();
        POINT p{};if(!GetCursorPos(&p))return;
        bool inside=inBounds(p);
        bool left=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0,right=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
        // A no-activate layered window may lose a mouse-up outside its bounds.
        // Polling the button state prevents an unfinished stroke from remaining stuck.
        if(scene_.drawing&&!left){
            Point endpoint{double(std::clamp<LONG>(p.x,bounds_.left,bounds_.right-1)-bounds_.left),
                           double(std::clamp<LONG>(p.y,bounds_.top,bounds_.bottom-1)-bounds_.top)};
            scene_.extend(endpoint);scene_.commit();
            if(GetCapture()==ink_.hwnd)ReleaseCapture();
            sceneDirty_=true;
        }
        if(options_.halo&&inside){
            if(haloDirty_)renderHalo(p);else if(!halo_.move(p.x-haloSize/2,p.y-haloSize/2))throw std::runtime_error("Cursor highlight update failed.");
        }else{halo_.hide();haloDirty_=true;}
        if(options_.clicks&&inside&&((left&&!previousLeft_)||(right&&!previousRight_))){
            clickPosition_=p;clickStart_=GetTickCount64();clickActive_=true;clickColor_=right?Color{255,83,95,255}:Color{68,193,255,255};
        }
        previousLeft_=left;previousRight_=right;
        if(clickActive_){
            double age=(GetTickCount64()-clickStart_)/420.0;
            if(age>=1||!options_.clicks){click_.hide();clickActive_=false;}
            else{
                auto r=click_.raster();r.clear();auto color=clickColor_;color.a=static_cast<uint8_t>(std::clamp(1.0-age,0.0,1.0)*245);
                r.ring({clickSize/2.0,clickSize/2.0},12+age*39,4.0,color);
                if(!click_.present(clickPosition_.x-clickSize/2,clickPosition_.y-clickSize/2))throw std::runtime_error("Click ring update failed.");
            }
        }
    }
    void stop(){
        active_=false;drawMode_=false;
        scene_.cancel();if(ink_.hwnd&&GetCapture()==ink_.hwnd)ReleaseCapture();
        for(int id:registered_)if(owner_)UnregisterHotKey(owner_,id);
        registered_.clear();toolbarToggleRegistered_=false;
        if(toolbar_){DestroyWindow(toolbar_);toolbar_=nullptr;}
        toolbarStatus_=haloCheck_=clickCheck_=colorSelect_=widthSelect_=radiusSelect_=hideButton_=nullptr;
        click_.destroy();halo_.destroy();ink_.destroy();scene_.clear();
        sceneDirty_=false;haloDirty_=true;clickActive_=false;changed_={};owner_=nullptr;
    }
};
}
