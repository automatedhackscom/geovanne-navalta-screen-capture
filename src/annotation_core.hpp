#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <limits>
#include <utility>

namespace geo::ink {
struct Point { double x=0,y=0; };
struct Color { uint8_t r=0,g=0,b=0,a=255; };
enum class Tool { Pen, Arrow, Rectangle, Ellipse, Highlighter };
inline constexpr Color palette[]={{255,206,50,255},{255,80,90,255},{53,220,255,255},{58,224,128,255},{255,255,255,255},{64,116,255,255},{18,25,38,255}};
inline constexpr int widths[]={3,6,10,15,22};
inline constexpr const wchar_t* toolNames[]={L"Pen",L"Arrow",L"Box",L"Ellipse",L"Marker"};
struct Options {
    bool enabled=true,halo=true,clicks=true,toolbar=true;
    int tool=0,color=0,width=1,radius=24;
    bool operator==(const Options&) const=default;
};
inline Options normalized(Options o){
    o.tool=std::clamp(o.tool,0,4);o.color=std::clamp(o.color,0,6);o.width=std::clamp(o.width,0,4);o.radius=std::clamp(o.radius,12,48);return o;
}
struct Mark {
    Tool tool=Tool::Pen;Color color=palette[0];double width=6;
    std::vector<Point> points;
};
inline double distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
struct Scene {
    static constexpr size_t maxMarks=1000,maxPoints=12000;
    std::vector<Mark> history;
    Mark draft;
    bool drawing=false;
    void begin(Tool tool,Color color,double width,Point p){
        draft=Mark{tool,color,width,{p}};drawing=true;
    }
    void extend(Point p){
        if(!drawing)return;
        if(draft.tool==Tool::Pen||draft.tool==Tool::Highlighter){
            if(draft.points.size()<maxPoints&&distance(draft.points.back(),p)>=1.0)draft.points.push_back(p);
        }else if(draft.points.size()==1)draft.points.push_back(p);
        else draft.points.back()=p;
    }
    bool commit(){
        if(!drawing)return false;
        drawing=false;
        if(history.size()>=maxMarks){draft=Mark{};return false;}
        history.push_back(std::move(draft));draft=Mark{};return true;
    }
    void cancel(){drawing=false;draft=Mark{};}
    bool undo(){if(drawing){cancel();return true;}if(history.empty())return false;history.pop_back();return true;}
    void clear(){history.clear();cancel();}
};
// Raster writes premultiplied BGRA in the native little-endian layout expected by
// UpdateLayeredWindow. All coordinates are local to the selected capture rectangle.
class Raster {
    uint32_t* pixels_;
    int w_,h_;
    std::vector<uint8_t>* coverageMask_=nullptr;
    int maskX_=0,maskY_=0,maskWidth_=0,maskHeight_=0;
public:
    Raster(uint32_t* data,int width,int height):pixels_(data),w_(width),h_(height){}
    void clear(uint8_t backgroundAlpha=0){
        std::fill_n(pixels_,static_cast<size_t>(w_)*h_,uint32_t(backgroundAlpha)<<24);
    }
    void blend(int x,int y,Color c,double coverage=1.0){
        if(x<0||y<0||x>=w_||y>=h_||coverage<=0)return;
        auto a=static_cast<unsigned>(std::lround(c.a*std::clamp(coverage,0.0,1.0)));
        if(!a)return;
        if(coverageMask_){
            int mx=x-maskX_,my=y-maskY_;
            if(mx>=0&&my>=0&&mx<maskWidth_&&my<maskHeight_){
                auto& target=(*coverageMask_)[static_cast<size_t>(my)*maskWidth_+mx];
                target=static_cast<uint8_t>(std::max<unsigned>(target,a));
            }
            return;
        }
        auto& d=pixels_[static_cast<size_t>(y)*w_+x];
        unsigned inv=255-a;
        auto mix=[&](unsigned src,unsigned dst){return (src*a+dst*inv+127)/255;};
        unsigned b=mix(c.b,d&255),g=mix(c.g,(d>>8)&255),r=mix(c.r,(d>>16)&255);
        unsigned alpha=a+(((d>>24)&255)*inv+127)/255;
        d=(alpha<<24)|(r<<16)|(g<<8)|b;
    }
    void disk(Point center,double radius,Color c){
        int l=std::max(0,static_cast<int>(std::floor(center.x-radius-1))),r=std::min(w_-1,static_cast<int>(std::ceil(center.x+radius+1)));
        int t=std::max(0,static_cast<int>(std::floor(center.y-radius-1))),b=std::min(h_-1,static_cast<int>(std::ceil(center.y+radius+1)));
        for(int y=t;y<=b;++y)for(int x=l;x<=r;++x)
            blend(x,y,c,radius+0.5-std::hypot(x+0.5-center.x,y+0.5-center.y));
    }
    void ring(Point center,double radius,double width,Color c){
        double outer=radius+width/2+1;
        int l=std::max(0,static_cast<int>(std::floor(center.x-outer))),r=std::min(w_-1,static_cast<int>(std::ceil(center.x+outer)));
        int t=std::max(0,static_cast<int>(std::floor(center.y-outer))),b=std::min(h_-1,static_cast<int>(std::ceil(center.y+outer)));
        for(int y=t;y<=b;++y)for(int x=l;x<=r;++x){
            double d=std::hypot(x+0.5-center.x,y+0.5-center.y);
            blend(x,y,c,width/2+0.5-std::abs(d-radius));
        }
    }
    void segment(Point a,Point b,double width,Color c){
        double length=distance(a,b),radius=std::max(0.5,width/2);
        // Split long diagonal strokes: each chunk has a small, clipped raster box.
        // This avoids scanning the entire bounding rectangle of a desktop-size diagonal.
        int steps=std::max(1,static_cast<int>(std::ceil(length/24.0)));
        for(int i=0;i<steps;++i){
            double f0=double(i)/steps,f1=double(i+1)/steps;
            Point p{a.x+(b.x-a.x)*f0,a.y+(b.y-a.y)*f0},q{a.x+(b.x-a.x)*f1,a.y+(b.y-a.y)*f1};
            double dx=q.x-p.x,dy=q.y-p.y,den=dx*dx+dy*dy;
            int l=std::max(0,static_cast<int>(std::floor(std::min(p.x,q.x)-radius-1)));
            int r=std::min(w_-1,static_cast<int>(std::ceil(std::max(p.x,q.x)+radius+1)));
            int t=std::max(0,static_cast<int>(std::floor(std::min(p.y,q.y)-radius-1)));
            int z=std::min(h_-1,static_cast<int>(std::ceil(std::max(p.y,q.y)+radius+1)));
            for(int y=t;y<=z;++y)for(int x=l;x<=r;++x){
                double px=x+0.5-p.x,py=y+0.5-p.y;
                double along=den>0?(px*dx+py*dy)/den:0;
                // Partition adjacent chunks at their shared plane to avoid excessive alpha buildup.
                if((i>0&&along<0)||(i+1<steps&&along>=1))continue;
                along=std::clamp(along,0.0,1.0);
                blend(x,y,c,radius+0.5-std::hypot(px-along*dx,py-along*dy));
            }
        }
    }
    void mark(const Mark& m){
        if(m.points.empty())return;
        auto a=m.points.front(),b=m.points.back();double width=m.width;auto color=m.color;
        if(m.tool==Tool::Highlighter){
            // Maximum alpha per individual stroke (rather than blending each overlapping
            // line segment), so a slowly drawn marker remains translucent.
            color.a=108;width=std::max(16.0,width*3.0);
            double minX=a.x,maxX=a.x,minY=a.y,maxY=a.y;
            for(auto p:m.points){minX=std::min(minX,p.x);maxX=std::max(maxX,p.x);minY=std::min(minY,p.y);maxY=std::max(maxY,p.y);}
            double margin=width/2+2;
            maskX_=std::max(0,static_cast<int>(std::floor(minX-margin)));maskY_=std::max(0,static_cast<int>(std::floor(minY-margin)));
            int right=std::min(w_,static_cast<int>(std::ceil(maxX+margin))),bottom=std::min(h_,static_cast<int>(std::ceil(maxY+margin)));
            maskWidth_=right-maskX_;maskHeight_=bottom-maskY_;if(maskWidth_<=0||maskHeight_<=0)return;
            std::vector<uint8_t> mask(static_cast<size_t>(maskWidth_)*maskHeight_,0);
            coverageMask_=&mask;
            if(m.points.size()==1)disk(a,width/2,color);
            else for(size_t i=1;i<m.points.size();++i)segment(m.points[i-1],m.points[i],width,color);
            coverageMask_=nullptr;
            for(int y=0;y<maskHeight_;++y)for(int x=0;x<maskWidth_;++x){
                auto alpha=mask[static_cast<size_t>(y)*maskWidth_+x];
                if(alpha){auto c=color;c.a=alpha;blend(x+maskX_,y+maskY_,c);}
            }
        }else if(m.tool==Tool::Pen){
            if(m.points.size()==1)disk(a,width/2,color);
            else for(size_t i=1;i<m.points.size();++i)segment(m.points[i-1],m.points[i],width,color);
        }else if(m.tool==Tool::Arrow){
            segment(a,b,width,color);double length=distance(a,b);
            if(length>=5){
                double ux=(b.x-a.x)/length,uy=(b.y-a.y)/length,head=std::min(length*.55,std::max(18.0,width*4));
                Point p{b.x-ux*head-uy*head*.55,b.y-uy*head+ux*head*.55};
                Point q{b.x-ux*head+uy*head*.55,b.y-uy*head-ux*head*.55};
                segment(b,p,width,color);segment(b,q,width,color);
            }
        }else if(m.tool==Tool::Rectangle){
            Point c{a.x,b.y},d{b.x,a.y};
            segment(a,d,width,color);segment(d,b,width,color);segment(b,c,width,color);segment(c,a,width,color);
        }else{
            Point center{(a.x+b.x)/2,(a.y+b.y)/2};
            double rx=std::abs(a.x-b.x)/2,ry=std::abs(a.y-b.y)/2;
            if(rx<1||ry<1){segment(a,b,width,color);return;}
            int steps=std::clamp(static_cast<int>(std::ceil(6.284*std::max(rx,ry)/12)),24,720);
            Point previous{center.x+rx,center.y};
            for(int i=1;i<=steps;++i){double angle=6.283185307179586*i/steps;
                Point next{center.x+rx*std::cos(angle),center.y+ry*std::sin(angle)};segment(previous,next,width,color);previous=next;}
        }
    }
    void render(const Scene& scene,bool acceptsInput){
        // Nonzero alpha makes even blank pixels hit-testable in drawing mode.
        clear(acceptsInput?1:0);
        for(const auto& m:scene.history)mark(m);
        if(scene.drawing)mark(scene.draft);
    }
};
}
