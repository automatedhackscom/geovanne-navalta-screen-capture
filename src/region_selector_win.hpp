#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <vector>
#include "region_selector.hpp"
#include "freehand.hpp"
#include "brush_selection.hpp"

namespace geo::region {

struct Outcome {
    Action action = Action::Cancel;
    Rect rect{};
    std::vector<Point> path{};
    ULONGLONG releaseTick=0;
    std::vector<uint8_t> brushMask;
    bool brushSelection=false;
    bool confirmed() const {
        return (action == Action::Capture || action == Action::CaptureCopy || action == Action::SelectOnly)
               && rect.isValid(kMinSize);
    }
};

class WindowsRegionSelector {
public:
    using Callback = std::function<void(Outcome)>;
    using LogCallback = std::function<void(const std::string&)>;
    using BrushPreviewCallback=std::function<void(Rect)>;

    static constexpr wchar_t kClassName[] = L"GeoRegionSelectorV132";

    // Alpha = 1 (0.39% opacity) is visually indistinguishable from clear while ensuring
    // UpdateLayeredWindow treats the selected interior as hit-test OPAQUE (never HTTRANSPARENT).
    static constexpr uint32_t kClearHitTestablePixel = 0x01000000u;

    WindowsRegionSelector() = default;
    ~WindowsRegionSelector() { cancel(); }
    WindowsRegionSelector(const WindowsRegionSelector&) = delete;
    WindowsRegionSelector& operator=(const WindowsRegionSelector&) = delete;

    bool active() const { return hwnd_ != nullptr; }
    HWND hwnd() const { return hwnd_; }
    uint64_t sessionId() const { return coordinator_.sessionId(); }
    const std::string& diagnosticsText() const { return diagBuffer_; }

    static bool registerClass(HINSTANCE inst) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = 0; // Do not enable CS_DBLCLKS; rapid clicks should remain normal button events.
        wc.lpfnWndProc = wndProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_CROSS);
        wc.lpszClassName = kClassName;
        ATOM atom = RegisterClassExW(&wc);
        return atom != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
    }

    bool start(HWND owner, const Rect& virtualBounds, const Options& opts,
               const Rect& lastConfirmed, Callback onDone, LogCallback onLog = nullptr,
               bool freehand = false, BrushPreviewCallback onBrushPreview=nullptr) {
        if (hwnd_ || !onDone || virtualBounds.empty()) return false;
        const int width = virtualBounds.width();
        const int height = virtualBounds.height();
        if (width < kMinSize || height < kMinSize) return false;

        // Guard against extreme multi-monitor bitmaps (> 64M px or > 32767 px per side).
        if (width > 32767 || height > 32767 ||
            static_cast<int64_t>(width) * height > 64'000'000LL) {
            return false;
        }

        freehand_=freehand;
        brush_.release();brushErase_=false;brushDirty_=false;brushToolbar_=true;
        brushButton_=-1;brushMouse_=0;wheelDelta_=0;brushHint_.clear();
        POINT mouse{};GetCursorPos(&mouse);brushCursor_={int(mouse.x),int(mouse.y)};
        if(freehand_){
            try{brush_.reset(virtualBounds,std::clamp(scalePx(48,queryDpiScale(owner)),8,512));}
            catch(...){brush_.release();return false;}
            MONITORINFO mi{};mi.cbSize=sizeof(mi);
            if(GetMonitorInfoW(MonitorFromPoint(mouse,MONITOR_DEFAULTTOPRIMARY),&mi))
                brushMonitor_=intersectRect(virtualBounds,{int(mi.rcMonitor.left),int(mi.rcMonitor.top),int(mi.rcMonitor.right),int(mi.rcMonitor.bottom)});
            else brushMonitor_=virtualBounds;
        }
        owner_ = owner;
        callback_ = std::move(onDone);
        logCallback_ = std::move(onLog);
        brushPreviewCallback_=std::move(onBrushPreview);
        finished_ = false;
        hoverHandle_ = Handle::None;
        hoverAction_ = Action::None;
        originX_ = virtualBounds.left;
        originY_ = virtualBounds.top;
        lastMoveLogTick_ = 0;
        diagBuffer_.clear();

        double dpiScale = queryDpiScale(owner);
        model_.begin(virtualBounds, opts, dpiScale, lastConfirmed);
        const uint64_t sid = ++nextSessionId_;
        CoordinatorHooks hooks;
        hooks.acquireCapture = [this]() -> bool {
            if (!hwnd_ || !IsWindow(hwnd_)) return false;
            SetCapture(hwnd_);
            return GetCapture() == hwnd_;
        };
        hooks.releaseCapture = [this]() {
            if (hwnd_ && GetCapture() == hwnd_) ReleaseCapture();
        };
        hooks.isCaptureOwned = [this]() -> bool {
            return hwnd_ && GetCapture() == hwnd_;
        };
        hooks.onTerminal = [this](const TerminalResult& r) {
            finishWith({r.action, r.rect});
        };
        hooks.onLog = [this](const std::string& msg) {
            logLine(msg);
        };
        coordinator_.beginSession(sid, std::move(hooks));

        const DWORD exStyle = WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW;
        const DWORD style = WS_POPUP;

        HINSTANCE inst = GetModuleHandleW(nullptr);
        registerClass(inst);
        hwnd_ = CreateWindowExW(
            exStyle, kClassName, L"", style,
            virtualBounds.left, virtualBounds.top, width, height,
            nullptr, nullptr, inst, this);
        if (!hwnd_) {
            logLine("CreateWindowExW failed error=" + std::to_string(GetLastError()));
            resetState();
            return false;
        }

        // Re-query DPI once the window lives on the actual virtual desktop.
        double winScale = queryDpiScale(hwnd_);
        if (std::abs(winScale - dpiScale) > 0.01) {
            model_.begin(virtualBounds, opts, winScale, lastConfirmed);
        }

        if (!createBuffers(width, height)) {
            logLine("createBuffers failed w=" + std::to_string(width) + " h=" + std::to_string(height));
            DestroyWindow(hwnd_);
            resetState();
            return false;
        }

        createFonts(model_.dpiScale());
        render();
        ShowWindow(hwnd_, SW_SHOW);
        SetWindowPos(hwnd_, HWND_TOPMOST, virtualBounds.left, virtualBounds.top,
                     width, height, SWP_SHOWWINDOW);
        SetForegroundWindow(hwnd_);
        SetFocus(hwnd_);
        if(freehand_)brushTimerActive_=SetTimer(hwnd_,kBrushTimer,16,nullptr)!=0;

        std::ostringstream o;
        o << "Selector opened hwnd=" << hwnd_
          << " exStyle=0x" << std::hex << exStyle
          << " style=0x" << style << std::dec
          << " virtual=(" << virtualBounds.left << "," << virtualBounds.top
          << ")-(" << virtualBounds.right << "," << virtualBounds.bottom << ")"
          << " dpiScale=" << model_.dpiScale()
          << " state=" << stateName(model_.state());
        logLine(o.str());
        return true;
    }

    void cancel() {
        if (!hwnd_) return;
        finishWith({Action::Cancel, {}});
    }

    static void flushCompositor() {
        HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
        if (!dwm) dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm) {
            using DwmFlushFn = HRESULT(WINAPI*)();
            DwmFlushFn fn = nullptr;
            const FARPROC raw = GetProcAddress(dwm, "DwmFlush");
            static_assert(sizeof(fn) == sizeof(raw), "Unexpected function pointer size.");
            if (raw) {
                std::memcpy(&fn, &raw, sizeof(fn));
                if(SUCCEEDED(fn()))return;
            }
        }
        GdiFlush();
    }

private:
    void logLine(const std::string& msg) {
        if (!model_.options().debugMode) return;
        SYSTEMTIME st{};
        GetLocalTime(&st);
        char ts[32];
        snprintf(ts, sizeof(ts), "%02u:%02u:%02u.%03u [tid=%lu] ",
                 st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
                 static_cast<unsigned long>(GetCurrentThreadId()));
        std::string line = std::string(ts) + msg + "\n";
        if (diagBuffer_.size() < 256 * 1024) diagBuffer_ += line;
        if (logCallback_) logCallback_(line);
    }

    static double queryDpiScale(HWND h) {
        UINT dpi = 96;
        using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
        const FARPROC raw = GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
        GetDpiForWindowFn fn = nullptr;
        static_assert(sizeof(fn) == sizeof(raw), "Unexpected function pointer size.");
        if (raw && h) {
            std::memcpy(&fn, &raw, sizeof(fn));
            UINT value = fn(h);
            if (value >= 72 && value <= 480) dpi = value;
        } else {
            HDC dc = GetDC(nullptr);
            if (dc) {
                dpi = static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSX));
                ReleaseDC(nullptr, dc);
            }
        }
        return std::clamp(static_cast<double>(dpi) / 96.0, 1.0, 4.0);
    }

    bool createBuffers(int w, int h) {
        releaseBuffers();
        HDC screen = GetDC(nullptr);
        if (!screen) return false;
        memDc_ = CreateCompatibleDC(screen);
        textDc_ = CreateCompatibleDC(screen);
        ReleaseDC(nullptr, screen);
        if (!memDc_ || !textDc_) {
            releaseBuffers();
            return false;
        }

        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h; // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;

        void* raw = nullptr;
        dib_ = CreateDIBSection(memDc_, &bi, DIB_RGB_COLORS, &raw, nullptr, 0);
        if (!dib_ || !raw) {
            releaseBuffers();
            return false;
        }
        pixels_ = static_cast<uint32_t*>(raw);
        oldBmp_ = SelectObject(memDc_, dib_);
        bufW_ = w;
        bufH_ = h;
        return true;
    }

    void releaseBuffers() {
        if (memDc_ && oldBmp_) {
            SelectObject(memDc_, oldBmp_);
            oldBmp_ = nullptr;
        }
        if (dib_) {
            DeleteObject(dib_);
            dib_ = nullptr;
        }
        if (textOldBmp_ && textDc_) {
            SelectObject(textDc_, textOldBmp_);
            textOldBmp_ = nullptr;
        }
        if (textDib_) {
            DeleteObject(textDib_);
            textDib_ = nullptr;
        }
        if (memDc_) {
            DeleteDC(memDc_);
            memDc_ = nullptr;
        }
        if (textDc_) {
            DeleteDC(textDc_);
            textDc_ = nullptr;
        }
        pixels_ = nullptr;
        textPixels_ = nullptr;
        bufW_ = 0;
        bufH_ = 0;
        textW_ = 0;
        textH_ = 0;
    }

    void ensureTextBuffer(int w, int h) {
        if (textDib_ && textW_ >= w && textH_ >= h) return;
        if (textOldBmp_ && textDc_) {
            SelectObject(textDc_, textOldBmp_);
            textOldBmp_ = nullptr;
        }
        if (textDib_) {
            DeleteObject(textDib_);
            textDib_ = nullptr;
        }
        textW_ = std::max(w, 256);
        textH_ = std::max(h, 48);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = textW_;
        bi.bmiHeader.biHeight = -textH_;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* raw = nullptr;
        textDib_ = CreateDIBSection(textDc_, &bi, DIB_RGB_COLORS, &raw, nullptr, 0);
        if (textDib_ && raw) {
            textPixels_ = static_cast<uint32_t*>(raw);
            textOldBmp_ = SelectObject(textDc_, textDib_);
        }
    }

    void createFonts(double scale) {
        releaseFonts();
        int uiPx = scalePx(13, scale);
        int dimPx = scalePx(13, scale);
        int hintPx = scalePx(16, scale);
        uiFont_ = CreateFontW(-uiPx, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        dimFont_ = CreateFontW(-dimPx, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        hintFont_ = CreateFontW(-hintPx, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    }

    void releaseFonts() {
        for (HFONT* f : {&uiFont_, &dimFont_, &hintFont_}) {
            if (*f) {
                DeleteObject(*f);
                *f = nullptr;
            }
        }
    }

    void resetState() {
        brush_.release();
        releaseFonts();
        releaseBuffers();
        hwnd_ = nullptr;
        owner_ = nullptr;
        callback_ = nullptr;
        logCallback_ = nullptr;
        brushPreviewCallback_=nullptr;
        hoverHandle_ = Handle::None;
        hoverAction_ = Action::None;
    }

    static inline uint32_t premul(uint32_t rgb, uint8_t a) {
        uint32_t r = ((rgb >> 16) & 0xFFu) * a / 255u;
        uint32_t g = ((rgb >> 8) & 0xFFu) * a / 255u;
        uint32_t b = (rgb & 0xFFu) * a / 255u;
        return (static_cast<uint32_t>(a) << 24) | (r << 16) | (g << 8) | b;
    }

    static inline uint32_t blendOver(uint32_t dst, uint32_t srcPremul) {
        uint32_t sa = (srcPremul >> 24) & 0xFFu;
        if (sa == 0) return dst;
        if (sa == 255) return srcPremul;
        uint32_t inv = 255u - sa;
        uint32_t da = (dst >> 24) & 0xFFu;
        uint32_t dr = (dst >> 16) & 0xFFu;
        uint32_t dg = (dst >> 8) & 0xFFu;
        uint32_t db = dst & 0xFFu;
        uint32_t sr = (srcPremul >> 16) & 0xFFu;
        uint32_t sg = (srcPremul >> 8) & 0xFFu;
        uint32_t sb = srcPremul & 0xFFu;
        uint32_t oa = sa + (da * inv + 127u) / 255u;
        uint32_t or_ = sr + (dr * inv + 127u) / 255u;
        uint32_t og = sg + (dg * inv + 127u) / 255u;
        uint32_t ob = sb + (db * inv + 127u) / 255u;
        return (std::min(oa, 255u) << 24) | (std::min(or_, 255u) << 16) |
               (std::min(og, 255u) << 8) | std::min(ob, 255u);
    }

    void fillRectBuffer(int l, int t, int r, int b, uint32_t colorPremul, bool blend = false) {
        l = std::clamp(l, 0, bufW_);
        r = std::clamp(r, 0, bufW_);
        t = std::clamp(t, 0, bufH_);
        b = std::clamp(b, 0, bufH_);
        if (r <= l || b <= t) return;
        for (int y = t; y < b; ++y) {
            uint32_t* row = pixels_ + static_cast<size_t>(y) * bufW_;
            if (!blend) {
                for (int x = l; x < r; ++x) row[x] = colorPremul;
            } else {
                for (int x = l; x < r; ++x) row[x] = blendOver(row[x], colorPremul);
            }
        }
    }

    void strokeRectBuffer(int l, int t, int r, int b, int thick, uint32_t colorPremul) {
        fillRectBuffer(l, t, r, t + thick, colorPremul, true);
        fillRectBuffer(l, b - thick, r, b, colorPremul, true);
        fillRectBuffer(l, t, l + thick, b, colorPremul, true);
        fillRectBuffer(r - thick, t, r, b, colorPremul, true);
    }

    void fillRoundedRect(int l, int t, int r, int b, int radius, uint32_t colorPremul,
                         bool blend = true, uint32_t borderPremul = 0, int borderW = 0) {
        int x0 = std::clamp(l, 0, bufW_);
        int x1 = std::clamp(r, 0, bufW_);
        int y0 = std::clamp(t, 0, bufH_);
        int y1 = std::clamp(b, 0, bufH_);
        if (x1 <= x0 || y1 <= y0) return;
        radius = std::max(0, std::min({radius, (r - l) / 2, (b - t) / 2}));
        const float rf = static_cast<float>(radius);

        for (int y = y0; y < y1; ++y) {
            uint32_t* row = pixels_ + static_cast<size_t>(y) * bufW_;
            for (int x = x0; x < x1; ++x) {
                float dx = 0.0f, dy = 0.0f;
                if (x < l + radius) dx = static_cast<float>((l + radius) - x);
                else if (x >= r - radius) dx = static_cast<float>(x - (r - radius - 1));
                if (y < t + radius) dy = static_cast<float>((t + radius) - y);
                else if (y >= b - radius) dy = static_cast<float>(y - (b - radius - 1));
                float dist = std::sqrt(dx * dx + dy * dy);
                if (dist > rf + 0.6f) continue;
                bool isBorder = borderW > 0 && (
                    x < l + borderW || x >= r - borderW ||
                    y < t + borderW || y >= b - borderW ||
                    (radius > 0 && dist >= rf - static_cast<float>(borderW)));
                uint32_t src = isBorder ? borderPremul : colorPremul;
                row[x] = blend ? blendOver(row[x], src) : src;
            }
        }
    }

    SIZE measureText(HFONT font, const std::wstring& text) {
        SIZE sz{0, 0};
        if (!textDc_ || text.empty()) return sz;
        HGDIOBJ old = SelectObject(textDc_, font ? font : uiFont_);
        GetTextExtentPoint32W(textDc_, text.c_str(), static_cast<int>(text.size()), &sz);
        SelectObject(textDc_, old);
        return sz;
    }

    void drawTextAlpha(int dstX, int dstY, int boxW, int boxH, HFONT font,
                       const std::wstring& text, uint32_t rgb,
                       UINT align = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX) {
        if (!textDc_ || text.empty() || boxW <= 0 || boxH <= 0) return;
        ensureTextBuffer(boxW, boxH);
        if (!textPixels_) return;
        for (int y = 0; y < boxH; ++y) {
            std::memset(textPixels_ + static_cast<size_t>(y) * textW_, 0, static_cast<size_t>(boxW) * sizeof(uint32_t));
        }
        HGDIOBJ old = SelectObject(textDc_, font ? font : uiFont_);
        SetBkMode(textDc_, TRANSPARENT);
        SetTextColor(textDc_, RGB(255, 255, 255));
        RECT rc{0, 0, boxW, boxH};
        DrawTextW(textDc_, text.c_str(), static_cast<int>(text.size()), &rc, align);
        SelectObject(textDc_, old);

        for (int y = 0; y < boxH; ++y) {
            int py = dstY + y;
            if (py < 0 || py >= bufH_) continue;
            uint32_t* srcRow = textPixels_ + static_cast<size_t>(y) * textW_;
            uint32_t* dstRow = pixels_ + static_cast<size_t>(py) * bufW_;
            for (int x = 0; x < boxW; ++x) {
                int px = dstX + x;
                if (px < 0 || px >= bufW_) continue;
                uint32_t c = srcRow[x];
                uint32_t lum = std::max({(c >> 16) & 0xFFu, (c >> 8) & 0xFFu, c & 0xFFu});
                if (lum > 0) {
                    dstRow[px] = blendOver(dstRow[px], premul(rgb, static_cast<uint8_t>(lum)));
                }
            }
        }
    }

    void layoutBrush() {
        Rect m=brushMonitor_.empty()?model_.bounds():brushMonitor_;
        int margin=std::min(16,std::max(2,m.width()/40));
        int w=std::min(m.width()-2*margin,scalePx(720,model_.dpiScale()));
        int h=std::min(m.height()-2*margin,scalePx(104,model_.dpiScale()));
        brushPanel_={m.left+(m.width()-w)/2,m.top+margin,m.left+(m.width()+w)/2,m.top+margin+h};
        int gap=std::max(2,std::min(6,w/100)),pad=gap*2;
        int rowTop=brushPanel_.top+h/2,rowEnd=brushPanel_.bottom-pad;
        const int units[]={14,14,7,7,13,13,22,10};
        int usable=std::max(8,w-2*pad-7*gap),i=0,sum=0;
        for(int unit:units){
            int l=brushPanel_.left+pad+usable*sum/100+i*gap;
            sum+=unit;
            brushButtons_[i]={l,rowTop,brushPanel_.left+pad+usable*sum/100+i*gap,rowEnd};++i;
        }
    }
    int brushHit(Point p) const {
        if(!brushToolbar_||!brushPanel_.contains(p))return -1;
        for(int i=0;i<8;++i)if(brushButtons_[i].contains(p))return i;
        return 8; // panel background is never a drawing target
    }
    void renderBrush(uint32_t dimColor){
        const auto& mask=brush_.pixels();
        if(mask.size()!=size_t(bufW_)*bufH_)return;
        const auto edge=premul(0x5EEAD4,235);
        // One contiguous pass. The selected area is clear and its real mask
        // boundary has a teal outline inside the selection.
        for(int y=0;y<bufH_;++y){
            size_t i=size_t(y)*bufW_;
            for(int x=0;x<bufW_;++x,++i){
                if(!mask[i]){pixels_[i]=dimColor;continue;}
                bool outline=x==0||x==bufW_-1||y==0||y==bufH_-1||
                    !mask[i-1]||!mask[i+1]||!mask[i-bufW_]||!mask[i+bufW_];
                pixels_[i]=outline?edge:kClearHitTestablePixel;
            }
        }
        layoutBrush();
        if(brushToolbar_){
            auto p=brushPanel_;int x=p.left-originX_,y=p.top-originY_,w=p.width(),h=p.height();
            fillRoundedRect(x,y,x+w,y+h,12,premul(0x101827,255),false,premul(0x3B526B,255),1);
            std::wstring title=brushHint_.empty()
                ?L"Brush selection  |  Wheel: "+std::to_wstring(brush_.radius()*2)+L" px  |  "+std::to_wstring(brush_.selected())+L" pixels"
                :brushHint_;
            drawTextAlpha(x+10,y+4,w-20,h/4,hintFont_,title,0xF2F7FF,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
            drawTextAlpha(x+10,y+h/4,w-20,h/4-2,uiFont_,L"Paint or outline  ·  Closed shapes auto-fill  ·  Right drag erases",0xA9BACD,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
            const wchar_t* labels[]={L"Paint",L"Erase",L"−",L"+",L"Undo",L"Clear",L"Record",L"Esc"};
            int hover=brushHit(brushCursor_);
            for(int i=0;i<8;++i){
                auto b=brushButtons_[i];
                bool enabled=i==4?brush_.canUndo():(i==5||i==6)?brush_.selected()>0:true;
                bool active=(i==0&&!brushErase_)||(i==1&&brushErase_);
                uint32_t col=i==6?0x0F766E:active?0x165C73:0x243448;
                if(!enabled)col=0x1C2635;
                else if(brushButton_==i)col=0x0E5269;
                else if(hover==i)col=i==6?0x0D9488:0x36516C;
                int bx=b.left-originX_,by=b.top-originY_;
                fillRoundedRect(bx,by,bx+b.width(),by+b.height(),7,premul(col,255),false,premul(active?0x5EEAD4:0x42546A,255),1);
                drawTextAlpha(bx,by,b.width(),b.height(),uiFont_,labels[i],enabled?0xFFFFFF:0x718198);
            }
        }
        if(brush_.drawing()||brushHit(brushCursor_)<0){
            int cx=brushCursor_.x-originX_,cy=brushCursor_.y-originY_,r=brush_.radius();
            const bool erasing=brushErase_||brushMouse_==2;
            const auto col=premul(erasing?0xFB7185:0x5EEAD4,255);
            for(int dy=-r;dy<=r;++dy){
                int dx=int(std::sqrt(std::max(0,r*r-dy*dy)));
                fillRectBuffer(cx-dx-1,cy+dy,cx-dx+2,cy+dy+1,col,false);
                fillRectBuffer(cx+dx-1,cy+dy,cx+dx+2,cy+dy+1,col,false);
            }
            // Also scan horizontally so the top and bottom arcs are continuous.
            for(int dx=-r;dx<=r;++dx){
                int dy=int(std::sqrt(std::max(0,r*r-dx*dx)));
                fillRectBuffer(cx+dx,cy-dy-1,cx+dx+1,cy-dy+2,col,false);
                fillRectBuffer(cx+dx,cy+dy-1,cx+dx+1,cy+dy+2,col,false);
            }
        }
    }
    void brushConfirm(Action action){
        if(brush_.drawing())return;
        const auto tick=GetTickCount64();
        auto selection=brush_.exportSelection();
        if(selection.mask.empty()){
            brushToolbar_=true;brushHint_=L"Paint a larger area (at least 32 x 32 px).";render();return;
        }
        Outcome o{action,selection.rect,{},tick,std::move(selection.mask),true};
        finishWith(std::move(o));
    }
    void brushCommand(int cmd){
        brushHint_.clear();
        switch(cmd){
            case 0:brushErase_=false;break;
            case 1:brushErase_=true;break;
            case 2:brush_.resize(-std::max(4,brush_.radius()/8));break;
            case 3:brush_.resize(std::max(4,brush_.radius()/8));break;
            case 4:if(!brush_.undo())brushHint_=L"No earlier stroke to undo.";else notifyBrushPreview();break;
            case 5:brush_.clear();notifyBrushPreview();break;
            case 6:brushConfirm(Action::Capture);return;
            case 7:finishWith({Action::Cancel,{}});return;
            default:break;
        }
        render();
    }
    void notifyBrushPreview(){
        if(brushPreviewCallback_){
            try{brushPreviewCallback_(brush_.selectionBounds());}
            catch(const std::exception& e){logLine(std::string("Brush encoder preflight skipped: ")+e.what());}
        }
    }
    bool handleBrushMessage(HWND w,UINT msg,WPARAM wp,LPARAM lp,LRESULT& result){
        switch(msg){
            case WM_TIMER:
                if(wp!=kBrushTimer)return false;
                if(brushDirty_){brushDirty_=false;render();}return true;
            case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:{
                if(brushMouse_||brushButton_>=0)return true;
                brushCursor_=screenFromClientLParam(lp);
                int hit=brushHit(brushCursor_);
                if(hit>=0){
                    if(msg==WM_LBUTTONDOWN&&hit<8){brushButton_=hit;SetCapture(w);if(GetCapture()!=w)brushButton_=-1;}
                    render();return true;
                }
                brushHint_.clear();brushMouse_=msg==WM_RBUTTONDOWN?2:1;
                SetCapture(w);if(GetCapture()!=w){brushMouse_=0;return true;}
                brush_.begin(brushCursor_,brushErase_||brushMouse_==2);render();return true;
            }
            case WM_MOUSEMOVE:
                brushCursor_=screenFromClientLParam(lp);
                if(brush_.drawing())brush_.move(brushCursor_);
                brushDirty_=true;if(!brushTimerActive_)render();return true;
            case WM_LBUTTONUP:case WM_RBUTTONUP:{
                brushCursor_=screenFromClientLParam(lp);
                if(msg==WM_LBUTTONUP&&brushButton_>=0){
                    int pressed=brushButton_;brushButton_=-1;
                    if(GetCapture()==w)ReleaseCapture();
                    if(brushHit(brushCursor_)==pressed)brushCommand(pressed);else render();
                    return true;
                }
                if(brushMouse_==(msg==WM_RBUTTONUP?2:1)){
                    brush_.move(brushCursor_);brush_.end();brushMouse_=0;
                    if(GetCapture()==w)ReleaseCapture();render();notifyBrushPreview();
                }
                return true;
            }
            case WM_MOUSEWHEEL:
                if(!brush_.drawing()){
                    wheelDelta_+=GET_WHEEL_DELTA_WPARAM(wp);
                    while(wheelDelta_>=WHEEL_DELTA){brush_.resize(std::max(4,brush_.radius()/8));wheelDelta_-=WHEEL_DELTA;}
                    while(wheelDelta_<=-WHEEL_DELTA){brush_.resize(-std::max(4,brush_.radius()/8));wheelDelta_+=WHEEL_DELTA;}
                    brushHint_.clear();render();
                }return true;
            case WM_CAPTURECHANGED:
                if(reinterpret_cast<HWND>(lp)!=w&&(brushMouse_||brushButton_>=0)){
                    brush_.end();brushMouse_=0;brushButton_=-1;render();
                }return true;
            case WM_CANCELMODE:case WM_DISPLAYCHANGE:
                finishWith({Action::Cancel,{}});return true;
            case WM_KEYDOWN:case WM_SYSKEYDOWN:
                if(wp==VK_ESCAPE){finishWith({Action::Cancel,{}});return true;}
                if(brush_.drawing()||brushButton_>=0)return true;
                if(wp==VK_RETURN){brushConfirm((GetKeyState(VK_CONTROL)&0x8000)&&(GetKeyState(VK_SHIFT)&0x8000)?Action::CaptureCopy:Action::Capture);return true;}
                if(wp==VK_TAB){brushToolbar_=!brushToolbar_;render();return true;}
                if(wp=='B')brushCommand(0);
                else if(wp=='E')brushCommand(1);
                else if(wp==VK_OEM_MINUS||wp==VK_SUBTRACT)brushCommand(2);
                else if(wp==VK_OEM_PLUS||wp==VK_ADD)brushCommand(3);
                else if(wp=='Z'&&(GetKeyState(VK_CONTROL)&0x8000))brushCommand(4);
                else if(wp=='C')brushCommand(5);
                return true;
            case WM_SETCURSOR:{
                POINT p{};GetCursorPos(&p);
                SetCursor(LoadCursorW(nullptr,brushHit({int(p.x),int(p.y)})>=0&&!brush_.drawing()?IDC_HAND:IDC_CROSS));
                result=TRUE;return true;
            }
            default:return false;
        }
    }

    void render() {
        if (!hwnd_ || !memDc_ || !pixels_) return;
        const auto& opts = model_.options();
        const double scale = model_.dpiScale();
        const uint32_t dimColor = premul(0x000000, static_cast<uint8_t>(opts.overlayOpacity));

        // 1. Fill entire virtual desktop overlay with translucent black.
        if(!freehand_)fillRectBuffer(0, 0, bufW_, bufH_, dimColor, false);

        const Rect sel = model_.selection();
        const State stNow = model_.state();
        const bool showSel = (stNow == State::Creating || stNow == State::Selected ||
                              stNow == State::Moving || stNow == State::Resizing ||
                              stNow == State::ButtonPressed) && !sel.empty();

        if (freehand_) {
            renderBrush(dimColor);
        } else if (showSel) {
            // 2. Visually clear interior with alpha=1 so mouse hit-testing ALWAYS hits our window
            // instead of passing clicks through to the desktop/app underneath!
            const int sl = sel.left - originX_;
            const int st = sel.top - originY_;
            const int sr = sel.right - originX_;
            const int sb = sel.bottom - originY_;
            fillRectBuffer(sl, st, sr, sb, kClearHitTestablePixel, false);

            // 3. Thin cyan selection border outside edges.
            const int bw = scalePx(opts.borderThickness, scale);
            const uint32_t borderCol = premul(opts.borderColor, 255);
            fillRectBuffer(sl - bw, st - bw, sr + bw, st, borderCol, true);
            fillRectBuffer(sl - bw, sb, sr + bw, sb + bw, borderCol, true);
            fillRectBuffer(sl - bw, st, sl, sb, borderCol, true);
            fillRectBuffer(sr, st, sr + bw, sb, borderCol, true);

            // 4. Eight DPI-scaled cyan resize handles when selected/manipulating.
            if (sel.isValid(kMinSize) && stNow != State::Creating) {
                const int hSize = model_.handleVisualSize();
                const int hitSz = model_.handleHitSize();
                const uint32_t hFill = premul(kDefaultHandleColor, 255);
                const uint32_t hEdge = premul(0x0B1A26, 240);
                const Handle* hs = allHandles();
                for (int i = 0; i < 8; ++i) {
                    Handle h = hs[i];
                    if (opts.debugVisual) {
                        Rect hitR = handleHitRect(sel, h, hitSz);
                        strokeRectBuffer(hitR.left - originX_, hitR.top - originY_,
                                         hitR.right - originX_, hitR.bottom - originY_,
                                         1, premul(0xFFD60A, 180));
                    }
                    Rect hr = handleVisualRect(sel, h, hSize);
                    int hl = hr.left - originX_;
                    int ht = hr.top - originY_;
                    int hrt = hr.right - originX_;
                    int hb = hr.bottom - originY_;
                    bool active = (h == hoverHandle_ || h == model_.activeHandle());
                    if (active) {
                        fillRectBuffer(hl - 2, ht - 2, hrt + 2, hb + 2, premul(0xFFFFFF, 235), true);
                    }
                    fillRectBuffer(hl - 1, ht - 1, hrt + 1, hb + 1, hEdge, true);
                    fillRectBuffer(hl, ht, hrt, hb, hFill, true);
                }
            }

            // 5. Real-time physical pixel dimension label pill.
            if (opts.showDimensions) {
                std::wstring dimText = formatDimensionText(sel, opts.showCoordinates);
                SIZE ts = measureText(dimFont_, dimText);
                int padX = scalePx(10, scale);
                int padY = scalePx(4, scale);
                int labelW = ts.cx + padX * 2;
                int labelH = ts.cy + padY * 2;
                int gap = scalePx(8, scale);
                Rect lr = computeDimensionLabelRect(sel, model_.bounds(), labelW, labelH, gap);
                int lx = lr.left - originX_;
                int ly = lr.top - originY_;
                fillRoundedRect(lx, ly, lx + labelW, ly + labelH, scalePx(6, scale),
                                premul(0x0D1520, 235), true, premul(opts.borderColor, 200), 1);
                drawTextAlpha(lx, ly, labelW, labelH, dimFont_, dimText, 0xFFFFFF);
            }

            // 6. Floating action toolbar (shown in Selected and ButtonPressed states).
            if ((stNow == State::Selected || stNow == State::ButtonPressed) && opts.showToolbar) {
                const auto& tb = model_.toolbar();
                if (!tb.buttons.empty()) {
                    fillRoundedRect(tb.bounds.left - originX_, tb.bounds.top - originY_,
                                    tb.bounds.right - originX_, tb.bounds.bottom - originY_,
                                    scalePx(10, scale), premul(0x101824, 255), true,
                                    premul(0x324259, 255), 1);

                    for (const auto& btn : tb.buttons) {
                        uint32_t base = 0x2E3540;
                        uint32_t hover = 0x3D4655;
                        uint32_t press = 0x1E232B;
                        switch (btn.action) {
                            case Action::Capture:
                                base = 0x1769E8; hover = 0x2B7EFF; press = 0x0F4EB3; break;
                            case Action::CaptureCopy:
                                base = 0x168A55; hover = 0x1FA86A; press = 0x0D663D; break;
                            case Action::SelectOnly:
                                base = 0x3B4B66; hover = 0x4E6387; press = 0x293548; break;
                            case Action::Cancel:
                                base = 0x2D323B; hover = 0x444C5A; press = 0x1D2128; break;
                            default: break;
                        }
                        bool isPressed = (stNow == State::ButtonPressed && btn.action == model_.pressedAction());
                        bool isHover = (btn.action == hoverAction_);
                        uint32_t col = isPressed ? press : (isHover ? hover : base);
                        int bx = btn.rect.left - originX_;
                        int by = btn.rect.top - originY_;
                        int bw_ = btn.rect.width();
                        int bh_ = btn.rect.height();
                        fillRoundedRect(bx, by, bx + bw_, by + bh_, scalePx(7, scale),
                                        premul(col, 255), true,
                                        isPressed ? premul(0xFFFFFF, 180)
                                                  : (isHover ? premul(0xFFFFFF, 130) : premul(0xFFFFFF, 40)),
                                        1);
                        drawTextAlpha(bx, by, bw_, bh_, uiFont_, btn.label, 0xFFFFFF);
                        if (opts.debugVisual) {
                            strokeRectBuffer(bx, by, bx + bw_, by + bh_, 1, premul(0xFF2D95, 220));
                        }
                    }
                }
            }
        } else {
            // 7. Clean Idle instruction banner.
            std::wstring hint = L"Drag to select  |  Move or resize  |  Enter / Capture to record  |  Esc to cancel";
            SIZE hs = measureText(hintFont_, hint);
            int padX = scalePx(18, scale);
            int padY = scalePx(10, scale);
            int boxW = hs.cx + padX * 2;
            int boxH = hs.cy + padY * 2;
            int hx = std::max(scalePx(24, scale), (bufW_ - boxW) / 2);
            int hy = scalePx(28, scale);
            fillRoundedRect(hx, hy, hx + boxW, hy + boxH, scalePx(10, scale),
                            premul(0x0D1520, 235), true, premul(opts.borderColor, 200), 1);
            drawTextAlpha(hx, hy, boxW, boxH, hintFont_, hint, 0xF5F9FF);
        }

        POINT srcPt{0, 0};
        POINT dstPt{originX_, originY_};
        SIZE sz{bufW_, bufH_};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(hwnd_, nullptr, &dstPt, &sz, memDc_, &srcPt, 0, &bf, ULW_ALPHA)) {
            logLine("UpdateLayeredWindow failed error=" + std::to_string(GetLastError()));
        }
    }

    static LPCWSTR cursorForHandle(Handle h) {
        switch (h) {
            case Handle::TopLeft:
            case Handle::BottomRight:  return IDC_SIZENWSE;
            case Handle::TopRight:
            case Handle::BottomLeft:   return IDC_SIZENESW;
            case Handle::TopCenter:
            case Handle::BottomCenter: return IDC_SIZENS;
            case Handle::MiddleLeft:
            case Handle::MiddleRight:  return IDC_SIZEWE;
            default:                   return IDC_CROSS;
        }
    }

    void updateCursor(Point screenPt) {
        State st = model_.state();
        if (st == State::Moving) {
            SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
            return;
        }
        if (st == State::Resizing) {
            SetCursor(LoadCursorW(nullptr, cursorForHandle(model_.activeHandle())));
            return;
        }
        if (st == State::ButtonPressed) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return;
        }
        if (st == State::Selected) {
            HitResult hit = model_.hitTest(screenPt);
            if (hit.zone == HitZone::Button) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return;
            }
            if (hit.zone == HitZone::Handle) {
                SetCursor(LoadCursorW(nullptr, cursorForHandle(hit.handle)));
                return;
            }
            if (hit.zone == HitZone::Inside) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
                return;
            }
        }
        SetCursor(LoadCursorW(nullptr, IDC_CROSS));
    }

    void finishWith(Outcome outcome) {
        if(!outcome.releaseTick)outcome.releaseTick=GetTickCount64();
        if (finished_) return;
        finished_ = true;
        logLine(std::string("finishWith action=") + actionName(outcome.action) +
                " rect=(" + std::to_string(outcome.rect.left) + "," + std::to_string(outcome.rect.top) +
                ")-(" + std::to_string(outcome.rect.right) + "," + std::to_string(outcome.rect.bottom) + ")");
        Callback cb = std::move(callback_);
        HWND win = hwnd_;
        hwnd_ = nullptr;

        if (win) {
            if(freehand_)KillTimer(win,kBrushTimer);
            coordinator_.releaseOwnedCaptureSafely("finish_with");
            if(GetCapture()==win)ReleaseCapture();
            ShowWindow(win, SW_HIDE);
            DestroyWindow(win);
        }
        if (outcome.action == Action::Capture || outcome.action == Action::CaptureCopy) {
            flushCompositor();
        }
        resetState();
        if (cb) cb(std::move(outcome));
    }

    Point screenFromClientLParam(LPARAM lp) const {
        POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(hwnd_ && ClientToScreen(hwnd_,&pt))return {int(pt.x),int(pt.y)};
        return {originX_ + GET_X_LPARAM(lp), originY_ + GET_Y_LPARAM(lp)};
    }

    LRESULT handleMessage(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if(freehand_&&!finished_){
            try{
                LRESULT result=0;
                if(handleBrushMessage(w,msg,wp,lp,result))return result;
            }catch(const std::exception& e){logLine(std::string("Brush selection error: ")+e.what());finishWith({Action::Cancel,{}});return 0;}
        }
        switch (msg) {
            case WM_NCHITTEST:
                // Guarantee the entire overlay receives mouse input (never HTTRANSPARENT).
                return HTCLIENT;
            case WM_MOUSEACTIVATE:
                return MA_ACTIVATE;
            case WM_ERASEBKGND:
                return 1;
            case WM_PAINT: {
                PAINTSTRUCT ps{};
                BeginPaint(w, &ps);
                EndPaint(w, &ps);
                return 0;
            }
            case WM_LBUTTONDBLCLK:
                return 0;
            case WM_SETCURSOR: {
                if (LOWORD(lp) == HTCLIENT) {
                    POINT cur{};
                    GetCursorPos(&cur);
                    updateCursor({cur.x, cur.y});
                    return TRUE;
                }
                break;
            }
            case WM_LBUTTONDOWN: {
                Point pt = screenFromClientLParam(lp);
                if (coordinator_.onPointerDown(pt) && hwnd_ == w && IsWindow(w) && !finished_) {
                    if (model_.state() == State::ButtonPressed) {
                        hoverAction_ = model_.pressedAction();
                    }
                    updateCursor(pt);
                    render();
                }
                return 0;
            }
            case WM_MOUSEMOVE: {
                Point pt = screenFromClientLParam(lp);
                State st = model_.state();
                if (st == State::ButtonPressed) {
                    Action over = model_.toolbar().hitTest(pt);
                    if (over != hoverAction_) {
                        hoverAction_ = over;
                        render();
                    }
                    updateCursor(pt);
                    return 0;
                }
                if (st == State::Creating || st == State::Moving || st == State::Resizing) {
                    if (coordinator_.onPointerMove(pt)) {
                        render();
                    }
                    updateCursor(pt);
                    ULONGLONG now = GetTickCount64();
                    if (model_.options().debugMode && now - lastMoveLogTick_ >= 120) {
                        lastMoveLogTick_ = now;
                        const Rect& r = model_.selection();
                        logLine(std::string("MOUSEMOVE state=") + stateName(st) +
                                " pt=(" + std::to_string(pt.x) + "," + std::to_string(pt.y) +
                                ") sel=(" + std::to_string(r.left) + "," + std::to_string(r.top) +
                                ")-(" + std::to_string(r.right) + "," + std::to_string(r.bottom) + ")");
                    }
                    return 0;
                }
                if (st == State::Selected) {
                    HitResult hit = model_.hitTest(pt);
                    Handle nh = (hit.zone == HitZone::Handle) ? hit.handle : Handle::None;
                    Action na = (hit.zone == HitZone::Button) ? hit.action : Action::None;
                    if (nh != hoverHandle_ || na != hoverAction_) {
                        hoverHandle_ = nh;
                        hoverAction_ = na;
                        render();
                    }
                    updateCursor(pt);
                }
                return 0;
            }
            case WM_LBUTTONUP: {
                const Point pt = screenFromClientLParam(lp);
                // Coordinator ALWAYS commits model_.onPointerUp(pt) BEFORE releasing capture.
                // Creation, moving and resizing are nonterminal. Only an
                // explicitly clicked toolbar action or Enter can confirm.
                const bool handled = coordinator_.onPointerUp(pt);
                if (handled && hwnd_ == w && IsWindow(w) && !finished_) {
                    hoverAction_ = model_.toolbar().hitTest(pt);
                    updateCursor(pt);
                    render();
                }
                return 0;
            }
            case WM_CANCELMODE: {
                const State before = model_.state();
                coordinator_.onCancelMode();
                if (hwnd_ == w && IsWindow(w) && !finished_ && before != model_.state()) {
                    render();
                }
                return 0;
            }
            case WM_CAPTURECHANGED: {
                const State before = model_.state();
                coordinator_.onCaptureChanged(reinterpret_cast<HWND>(lp) == w);
                if (hwnd_ == w && IsWindow(w) && !finished_ && before != model_.state()) {
                    render();
                }
                return 0;
            }
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN: {
                const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;

                if (wp == VK_ESCAPE) {
                    coordinator_.onKeyCancel();
                    return 0;
                }
                if (wp == VK_RETURN) {
                    coordinator_.onKeyConfirm(rectangleEnterAction(ctrl,shift));
                    return 0;
                }
                int dx = 0, dy = 0;
                if (wp == VK_LEFT) dx = -1;
                else if (wp == VK_RIGHT) dx = 1;
                else if (wp == VK_UP) dy = -1;
                else if (wp == VK_DOWN) dy = 1;
                if (dx != 0 || dy != 0) {
                    int step = shift ? 10 : 1;
                    bool changed = alt ? model_.onKeyResize(dx * step, dy * step)
                                       : model_.onKeyMove(dx * step, dy * step);
                    if (changed) render();
                    return 0;
                }
                break;
            }
            case WM_DISPLAYCHANGE: {
                if (model_.requestCancel()) {
                    finishWith({Action::Cancel, {}});
                }
                return 0;
            }
            case WM_CLOSE: {
                finishWith({Action::Cancel, {}});
                return 0;
            }
            case WM_DESTROY: {
                if (!finished_) {
                    finished_ = true;
                    Callback cb = std::move(callback_);
                    resetState();
                    if (cb) cb({Action::Cancel, {}});
                }
                return 0;
            }
            case WM_NCDESTROY: {
                SetWindowLongPtrW(w, GWLP_USERDATA, 0);
                return DefWindowProcW(w, msg, wp, lp);
            }
        }
        return DefWindowProcW(w, msg, wp, lp);
    }

    static LRESULT CALLBACK wndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            auto* self = static_cast<WindowsRegionSelector*>(cs->lpCreateParams);
            SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            if (self) self->hwnd_ = w;
            return DefWindowProcW(w, msg, wp, lp);
        }
        auto* self = reinterpret_cast<WindowsRegionSelector*>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (self) return self->handleMessage(w, msg, wp, lp);
        return DefWindowProcW(w, msg, wp, lp);
    }

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    SelectorModel model_{};
    PointerEventCoordinator coordinator_{model_};
    uint64_t nextSessionId_ = 0;
    Callback callback_{};
    LogCallback logCallback_{};
    BrushPreviewCallback brushPreviewCallback_{};
    bool finished_ = false;
    bool freehand_=false;
    static constexpr UINT_PTR kBrushTimer=1009;
    BrushModel brush_;
    bool brushErase_=false,brushDirty_=false,brushToolbar_=true,brushTimerActive_=false;
    int brushButton_=-1,brushMouse_=0,wheelDelta_=0;
    Point brushCursor_{};
    Rect brushMonitor_{},brushPanel_{};
    std::array<Rect,8> brushButtons_{};
    std::wstring brushHint_;
    int originX_ = 0;
    int originY_ = 0;
    ULONGLONG lastMoveLogTick_ = 0;
    std::string diagBuffer_;

    Handle hoverHandle_ = Handle::None;
    Action hoverAction_ = Action::None;

    HDC memDc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ oldBmp_ = nullptr;
    uint32_t* pixels_ = nullptr;
    int bufW_ = 0;
    int bufH_ = 0;

    HDC textDc_ = nullptr;
    HBITMAP textDib_ = nullptr;
    HGDIOBJ textOldBmp_ = nullptr;
    uint32_t* textPixels_ = nullptr;
    int textW_ = 0;
    int textH_ = 0;

    HFONT uiFont_ = nullptr;
    HFONT dimFont_ = nullptr;
    HFONT hintFont_ = nullptr;
};

} // namespace geo::region
