#include "../src/brush_selection.hpp"
#include "../src/freehand.hpp"
#include <cassert>
#include <iostream>
#include <queue>
#include <random>
using namespace geo::region;

void curve(BrushModel& m,Point center,int radius,bool close=true){
    constexpr double pi=3.14159265358979323846;
    m.begin({center.x+radius,center.y},false);
    for(int i=1;i<=(close?96:72);++i){
        double t=2*pi*i/96;
        m.move({center.x+int(std::lround(radius*std::cos(t))),center.y+int(std::lround(radius*std::sin(t)))});
    }
    m.end();
}
int main(){
    const Rect bounds{-200,-120,200,120};
    BrushModel m;m.reset(bounds,8);
    auto px=[&](int x,int y){return m.pixels()[size_t(y-bounds.top)*bounds.width()+x-bounds.left];};
    curve(m,{-90,0},44);
    assert(px(-90,0)==255&&px(-90,20)==255&&px(-90,-20)==255);
    assert(px(-90,60)==0&&px(0,0)==0);
    auto first=m.pixels();auto count=m.selected();
    curve(m,{90,0},44);
    assert(px(-90,0)==255&&px(90,0)==255&&px(0,0)==0&&px(90,60)==0);
    // Every pixel whose center lies deep inside either circle must be included.
    for(int y=-44;y<=44;++y)for(int x=-44;x<=44;++x)
        if(x*x+y*y<=40*40)assert(px(-90+x,y)==255&&px(90+x,y)==255);
    auto two=m.pixels();auto twoCount=m.selected();
    auto capture=m.exportSelection();
    assert((capture.rect==Rect{-142,-52,143,53}));
    for(int y=capture.rect.top;y<capture.rect.bottom;++y)
        for(int x=capture.rect.left;x<capture.rect.right;++x){
            uint8_t value=capture.mask[size_t(y-capture.rect.top)*capture.rect.width()+x-capture.rect.left];
            assert(value==px(x,y));
            auto color=maskedPixel(0xFF3366AA,value);
            assert((color&0xFFFFFF)==(value?0x3366AA:0));
        }
    assert(m.undo()&&m.pixels()==first&&m.selected()==count);
    curve(m,{90,0},44);assert(m.pixels()==two);
    m.begin({-90,0},true);m.end();assert(px(-90,0)==0&&px(-90,20)==255);
    auto erased=m.pixels();
    m.begin({0,-100},false);m.move({0,-55});m.end();
    assert(px(-90,0)==0&&px(90,0)==255); // unrelated paint must not refill erased hole
    assert(m.undo()&&m.pixels()==erased);
    assert(m.undo()&&m.pixels()==two&&m.selected()==twoCount);
    m.begin({-90,0},true);m.end();m.begin({-90,0},false);m.end();
    assert(px(-90,0)==255); // deliberately repainting an erased pixel works
    m.clear();assert(m.selected()==0&&m.exportSelection().mask.empty());
    assert(m.undo()&&px(-90,0)==255&&px(90,0)==255);
    m.clear();
    curve(m,{0,0},48,false);assert(px(0,0)==0); // open curve must not fill
    m.clear();
    // Enclosure spanning multiple separate paint strokes fills once the gap closes.
    m.begin({-60,-40},false);m.move({60,-40});m.move({60,40});m.end();
    assert(px(0,0)==0);
    m.begin({60,40},false);m.move({-60,40});m.move({-60,-40});m.end();
    assert(px(0,0)==255&&px(0,60)==0);
    assert(m.undo()&&px(0,0)==0);
    // Concave region: its actual enclosed interior only, not bounding rectangle.
    m.clear();m.begin({-80,-60},false);m.move({80,-60});m.move({80,-15});
    m.move({-15,-15});m.move({-15,60});m.move({-80,60});m.move({-80,-60});m.end();
    assert(px(50,-40)==255&&px(-50,40)==255&&px(50,40)==0);
    // A stroke clipped by the desktop edge does not fill an open region.
    m.clear();m.begin({-200,-60},false);m.move({-100,-60});m.move({-100,60});m.move({-200,60});m.end();
    assert(px(-150,0)==0);
    // Erase every pixel, then select a new ring: no stale exclusions.
    m.clear();m.resize(24);m.begin({0,0},false);m.end();
    m.begin({0,0},true);m.end();assert(m.selected()==0);
    m.resize(-24);curve(m,{0,0},44);assert(px(0,0)==255);
    // Independent full-screen per-pixel BFS oracle vs production scanline
    // fill on random open and closed strokes (including clipping).
    std::mt19937 gen(140);
    constexpr int w=137,h=113;
    for(int n=0;n<100;++n){
        BrushModel test;test.reset({-40,-30,-40+w,-30+h},8+int(gen()%7));
        auto point=[&](){return Point{int(gen()%w)-40,int(gen()%h)-30};};
        Point a=point();test.begin(a,false);
        for(int k=0;k<3+int(gen()%8);++k)test.move(point());
        if(n%2==0)test.move(a);
        auto raw=test.pixels();std::vector<bool> exterior(raw.size(),false);std::queue<int> q;
        auto visit=[&](int x,int y){
            if(x<0||x>=w||y<0||y>=h)return;
            int i=y*w+x;if(raw[i]||exterior[i])return;
            exterior[i]=true;q.push(i);
        };
        for(int x=0;x<w;++x){visit(x,0);visit(x,h-1);}
        for(int y=0;y<h;++y){visit(0,y);visit(w-1,y);}
        while(!q.empty()){int i=q.front();q.pop();int x=i%w,y=i/w;
            visit(x-1,y);visit(x+1,y);visit(x,y-1);visit(x,y+1);}
        test.end();const auto& actual=test.pixels();
        for(size_t i=0;i<raw.size();++i)assert(actual[i]==(raw[i]||!exterior[i]?255:0));
        assert(test.selected()==size_t(std::count(actual.begin(),actual.end(),uint8_t(255))));
        assert(test.undo()&&test.selected()==0);
    }
    std::cout<<"PASS two filled circles, no black centers, black gap/exterior, concave/partial/open shapes, erase/undo/clear, 100 independent BFS oracle comparisons\n";
}
