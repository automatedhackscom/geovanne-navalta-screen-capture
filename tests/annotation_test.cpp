#include "../src/annotation_core.hpp"
#include <cassert>
#include <iostream>
int main(){
    using namespace geo::ink;
    constexpr int w=240,h=180;
    std::vector<uint32_t> pixels(w*h);
    Raster raster(pixels.data(),w,h);Scene scene;
    auto at=[&](int x,int y){return pixels[y*w+x];};
    raster.render(scene,false);assert(at(10,10)==0);
    raster.render(scene,true);assert(at(10,10)==0x01000000);
    scene.begin(Tool::Pen,palette[1],6,{10,10});scene.extend({100,10});assert(scene.commit());
    raster.render(scene,false);assert((at(50,10)>>24)>240);assert(at(50,30)==0);
    scene.begin(Tool::Arrow,palette[2],5,{15,45});scene.extend({155,45});assert(scene.commit());
    raster.render(scene,false);assert((at(100,45)>>24)>240);assert((at(141,52)>>24)>100);
    scene.begin(Tool::Rectangle,palette[3],4,{12,70});scene.extend({92,130});assert(scene.commit());
    raster.render(scene,false);assert((at(12,100)>>24)>240);assert(at(50,100)==0);
    scene.begin(Tool::Ellipse,palette[4],4,{120,80});scene.extend({220,160});assert(scene.commit());
    raster.render(scene,false);assert((at(170,80)>>24)>200);assert(at(170,120)==0);
    scene.begin(Tool::Highlighter,palette[0],6,{-30,165});for(int x=-28;x<=210;x+=2)scene.extend({double(x),165});assert(scene.commit());
    raster.render(scene,false);auto alpha=at(80,165)>>24;assert(alpha>=90&&alpha<=108);
    assert(scene.undo());raster.render(scene,false);assert(at(80,165)==0);
    scene.clear();raster.render(scene,false);assert(at(50,10)==0);
    raster.ring({100,90},24,3,palette[0]);assert((at(124,90)>>24)>180&&at(100,90)==0);
    auto o=normalized(Options{true,true,true,true,9,-1,9,100});assert(o.tool==4&&o.color==0&&o.width==4&&o.radius==48);
    std::cout<<"Annotation tests passed: pen, arrow, rectangle, ellipse, highlighter, alpha, clipping, undo, clear, and cursor ring.\n";
}
