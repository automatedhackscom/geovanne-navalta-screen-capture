#include "../src/brush_selection.hpp"
#include "../src/freehand.hpp"
#include "../src/frame_schedule.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace geo::region;
int main(){
    // Capsule vs independent distance-to-segment oracle, including diagonal,
    // reversed, horizontal, vertical, zero-length and clipped coordinates.
    Rect screen{-80,-60,70,90};std::mt19937 rng(139);
    for(int n=0;n<120;++n){
        Point a{int(rng()%150)-80,int(rng()%150)-60},b{int(rng()%150)-80,int(rng()%150)-60};
        int radius=8+int(rng()%24);std::vector<uint8_t> got(size_t(screen.width())*screen.height());
        brushCapsule(a,b,radius,screen,[&](int y,int l,int r){
            assert(l>=screen.left&&r<=screen.right&&l<r&&y>=screen.top&&y<screen.bottom);
            for(int x=l;x<r;++x)got[size_t(y-screen.top)*screen.width()+x-screen.left]=255;
        });
        double dx=b.x-a.x,dy=b.y-a.y,d=dx*dx+dy*dy;
        for(int y=screen.top;y<screen.bottom;++y)for(int x=screen.left;x<screen.right;++x){
            double t=d?std::clamp(((x-a.x)*dx+(y-a.y)*dy)/d,0.,1.):0.;
            double ex=x-a.x-t*dx,ey=y-a.y-t*dy;
            bool want=ex*ex+ey*ey<=double(radius)*radius+1e-7;
            assert(bool(got[size_t(y-screen.top)*screen.width()+x-screen.left])==want);
        }
    }
    BrushModel m;m.reset({-200,-100,200,100},16);
    auto pixel=[&](int x,int y){return m.pixels()[size_t(y+100)*400+x+200];};
    // A single open stroke and disjoint second stroke; no closing line or filled polygon.
    m.begin({-150,-50},false);m.move({-80,-50});m.move({-80,20});m.end();
    assert(pixel(-120,-50)==255&&pixel(-80,0)==255&&pixel(-130,0)==0);
    auto first=m.pixels();auto firstCount=m.selected();
    m.begin({120,50},false);m.move({175,50});m.end();
    assert(pixel(120,50)==255&&pixel(0,0)==0);
    auto two=m.pixels();auto twoCount=m.selected();
    m.begin({-100,-50},true);m.end();assert(pixel(-100,-50)==0);
    assert(m.undo()&&m.pixels()==two&&m.selected()==twoCount);
    assert(m.undo()&&m.pixels()==first&&m.selected()==firstCount);
    m.clear();assert(m.selected()==0&&m.exportSelection().mask.empty());
    assert(m.undo()&&m.pixels()==first);
    auto r=m.exportSelection();assert((r.rect==Rect{-166,-66,-63,37}));
    assert(r.mask.size()==size_t(r.rect.width())*r.rect.height());
    assert(std::count(r.mask.begin(),r.mask.end(),uint8_t(255))==int(m.selected()));
    auto sample=[&](int x,int y){return r.mask[size_t(y-r.rect.top)*r.rect.width()+x-r.rect.left];};
    assert(sample(-120,-50)==255&&sample(-130,0)==0);
    assert((maskedPixel(0xFFFF0000,sample(-130,0))&0xFFFFFF)==0);
    // Edges and a gap across negative-origin monitors.
    m.clear();m.begin({-200,-100},false);m.end();m.begin({199,99},false);m.end();
    auto clipped=m.exportSelection();assert((clipped.rect==Rect{-200,-100,200,100}));
    assert(clipped.mask.front()==255&&clipped.mask.back()==255&&pixel(0,0)==0);
    m.clear();m.resize(-10000);assert(m.radius()==8);m.begin({0,0},false);m.end();
    assert(m.exportSelection().mask.empty()); // min recording extent, not a polygon requirement
    m.resize(10000);assert(m.radius()==512);m.release();assert(m.pixels().empty());
    assert(reachedSlot(-100,30,300)==0&&reachedSlot(10000000,30,300)==30&&reachedSlot(100000000,30,300)==299);
    FrameScheduleStats st;int next=st.advance(1,4);assert(next==4&&st.scheduler==3);
    ++st.idle;++st.backpressure;++st.fresh;st.deadline+=3;
    assert(st.accounted()==10&&st.repeated()==8&&st.performanceGaps()==7);
    std::cout<<"PASS brush capsule oracle, open/disjoint strokes, eraser, undo, clear, exact crop, clipping, padding mask, min size, scheduler accounting\n";
}
