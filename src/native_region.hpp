#pragma once
#include "freehand.hpp"
#include <windows.h>
#include <memory>
#include <vector>
#include <cstring>
namespace geo::region {
// One DC per thread; prepare before showing selector, allocate exact DIB once.
// No FFmpeg/GDI-grab coordinate conversion; BitBlt operates in physical pixels.
class NativeGrabber {
    HDC screen_=nullptr,mem_=nullptr;
    HBITMAP bitmap_=nullptr; HGDIOBJ old_=nullptr;
    uint32_t* pixels_=nullptr; int w_=0,h_=0;
    void clearBitmap(){
        if(old_)SelectObject(mem_,old_);
        if(bitmap_)DeleteObject(bitmap_);
        bitmap_=nullptr;old_=nullptr;pixels_=nullptr;
    }
public:
    NativeGrabber(){
        screen_=GetDC(nullptr);
        if(screen_)mem_=CreateCompatibleDC(screen_);
        if(!screen_||!mem_){if(screen_)ReleaseDC(nullptr,screen_);throw std::runtime_error("Cannot initialize native desktop capture.");}
    }
    ~NativeGrabber(){clearBitmap();if(mem_)DeleteDC(mem_);if(screen_)ReleaseDC(nullptr,screen_);}
    NativeGrabber(const NativeGrabber&)=delete; NativeGrabber& operator=(const NativeGrabber&)=delete;
    void grab(const Rect& r,bool cursor,const std::vector<uint8_t>& mask,uint32_t background,std::vector<uint32_t>& out){
        const int w=r.width(),h=r.height(),pw=evenPad(w),ph=evenPad(h);
        if(!r.isValid(kMinSize)||int64_t(w)*h>64'000'000)throw std::runtime_error("Invalid native capture bounds.");
        if(!mask.empty()&&mask.size()!=size_t(w)*h)throw std::runtime_error("Freehand mask dimensions changed.");
        if(!bitmap_||w_!=w||h_!=h){
            clearBitmap();BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;
            bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
            void* ptr=nullptr;bitmap_=CreateDIBSection(mem_,&bi,DIB_RGB_COLORS,&ptr,nullptr,0);
            if(!bitmap_||!ptr)throw std::runtime_error("Cannot allocate native capture bitmap.");
            old_=SelectObject(mem_,bitmap_);if(!old_||old_==HGDI_ERROR){old_=nullptr;throw std::runtime_error("Cannot select native bitmap.");}
            pixels_=static_cast<uint32_t*>(ptr);w_=w;h_=h;
        }
        // Clear first so non-monitor gaps cannot contain stale data.
        std::fill_n(pixels_,size_t(w)*h,0u);
        if(!BitBlt(mem_,0,0,w,h,screen_,r.left,r.top,SRCCOPY|CAPTUREBLT))
            throw std::runtime_error("Native desktop capture failed (display changed or inaccessible).");
        if(cursor){
            CURSORINFO ci{};ci.cbSize=sizeof(ci);
            if(GetCursorInfo(&ci)&&(ci.flags&CURSOR_SHOWING)){
                ICONINFO ii{};
                if(GetIconInfo(ci.hCursor,&ii)){
                    DrawIconEx(mem_,ci.ptScreenPos.x-r.left-int(ii.xHotspot),ci.ptScreenPos.y-r.top-int(ii.yHotspot),ci.hCursor,0,0,0,nullptr,DI_NORMAL);
                    if(ii.hbmColor)DeleteObject(ii.hbmColor);
                    if(ii.hbmMask)DeleteObject(ii.hbmMask);
                }
            }
        }
        GdiFlush();
        out.resize(size_t(pw)*ph);
        if(pw!=w||ph!=h)std::fill(out.begin(),out.end(),background&0xFFFFFFu);
        for(int y=0;y<h;++y){
            auto src=pixels_+size_t(y)*w;auto dst=out.data()+size_t(y)*pw;
            if(mask.empty()){
                for(int x=0;x<w;++x)dst[x]=src[x]|0xFF000000u;
            }else for(int x=0;x<w;++x)dst[x]=maskedPixel(src[x],mask[size_t(y)*w+x],background);
        }
    }
};
}
