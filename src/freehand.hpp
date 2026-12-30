#pragma once
#include "region_selector.hpp"
#include <stdexcept>
#include <limits>
namespace geo::region {
// Coordinates are physical screen pixel edges. The capture rectangle is half-open.
inline Rect pathBounds(const std::vector<Point>& path, const Rect& screen) {
    if(path.empty()) return {};
    Rect r{path.front().x,path.front().y,path.front().x,path.front().y};
    for(auto p:path){r.left=std::min(r.left,p.x);r.top=std::min(r.top,p.y);
        r.right=std::max(r.right,p.x);r.bottom=std::max(r.bottom,p.y);}
    return intersectRect(r,screen);
}
inline Point clampPathPoint(Point p,Rect bounds){
    return {std::clamp(p.x,bounds.left,bounds.right),std::clamp(p.y,bounds.top,bounds.bottom)};
}
// Remove only redundant collinear samples: never move the user's boundary.
inline void appendDrawingPoint(std::vector<Point>& path,Point p){
    if(!path.empty()&&path.back()==p)return;
    if(path.size()>=2){auto a=path[path.size()-2],b=path.back();
        int64_t dx=int64_t(b.x)-a.x,dy=int64_t(b.y)-a.y;
        int64_t ex=int64_t(p.x)-b.x,ey=int64_t(p.y)-b.y;
        if(dx*ey==dy*ex&&dx*ex+dy*ey>=0){path.back()=p;return;}
    }
    path.push_back(p);
}
struct Span { int left,right; };
// Even-odd scan conversion. No pixel with its center outside the drawn boundary
// is ever copied; this also handles concave and self-intersecting paths.
inline std::vector<Span> pathSpans(const std::vector<Point>& path,const Rect& bounds,int y,double sampleY=.5,double sampleX=.5){
    std::vector<double> xs; xs.reserve(path.size()/2+1);
    if(path.size()<3)return {};
    const double cy=y+sampleY;
    for(size_t i=0,j=path.size()-1;i<path.size();j=i++){
        auto a=path[j],b=path[i];
        if((a.y>cy)!=(b.y>cy))xs.push_back(a.x+(cy-a.y)*double(b.x-a.x)/double(b.y-a.y));
    }
    std::sort(xs.begin(),xs.end());
    std::vector<Span> spans;
    for(size_t i=1;i<xs.size();i+=2){
        int l=std::clamp(int(std::ceil(xs[i-1]-sampleX)),bounds.left,bounds.right);
        int r=std::clamp(int(std::ceil(xs[i]-sampleX)),bounds.left,bounds.right);
        if(l<r)spans.push_back({l,r});
    }
    return spans;
}
inline std::vector<uint8_t> buildMask(const std::vector<Point>& path,const Rect& r){
    if(path.size()<3||!r.isValid(kMinSize)||int64_t(r.width())*r.height()>64'000'000)
        throw std::runtime_error("Freehand shape is too small or too large.");
    const size_t w=r.width();std::vector<uint8_t> mask(w*r.height(),0);
    std::vector<uint8_t> coverage(w);
    bool any=false;
    for(int y=r.top;y<r.bottom;++y){
        auto center=pathSpans(path,r,y);
        if(center.empty())continue;
        std::fill(coverage.begin(),coverage.end(),0);
        for(double sy:{.25,.75})for(double sx:{.25,.75})
            for(auto s:pathSpans(path,r,y,sy,sx))
                for(int x=s.left;x<s.right;++x)++coverage[x-r.left];
        for(auto s:center)for(int x=s.left;x<s.right;++x){
            // Interior-only antialiasing: never reveal a pixel outside the center test.
            mask[size_t(y-r.top)*w+(x-r.left)]=uint8_t(std::max(1,int(coverage[x-r.left]))*255/4);
            any=true;
        }
    }
    if(!any)throw std::runtime_error("Freehand selection has no interior pixels. Draw a closed area.");
    return mask;
}
inline int evenPad(int n){return n+(n%2);}
inline uint32_t maskedPixel(uint32_t bgra,uint8_t a,uint32_t background=0){
    if(!a)return background&0xFFFFFFu;
    if(a==255)return bgra|0xFF000000u;
    // RGB outside the boundary is replaced BEFORE it reaches the disk or encoder.
    uint32_t out=uint32_t(a)<<24;
    for(unsigned shift:{0u,8u,16u}){
        unsigned s=(bgra>>shift)&255,b=(background>>shift)&255;
        out|=((s*a+b*(255-a)+127)/255)<<shift;
    }
    return out;
}
inline uint64_t spoolBytes(int w,int h,int fps,int duration){
    return uint64_t(evenPad(w))*evenPad(h)*4*fps*duration;
}
}
