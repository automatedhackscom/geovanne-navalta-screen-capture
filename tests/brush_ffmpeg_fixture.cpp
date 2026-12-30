#include "../src/brush_selection.hpp"
#include "../src/freehand.hpp"
#include <iostream>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
using namespace geo::region;
int main(){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    BrushModel m;m.reset({0,0,101,99},16);
    m.begin({0,0},false);m.move({40,20});m.end();
    m.begin({100,98},false);m.move({69,78});m.end();
    m.resize(-8);m.begin({25,15},true);m.end();
    auto sel=m.exportSelection();
    if(sel.rect!=Rect{0,0,101,99})return 1;
    const int w=102,h=100;
    std::vector<uint8_t> alpha(w*h);
    std::vector<uint32_t> pixels(size_t(w)*h);
    for(int y=0;y<99;++y)for(int x=0;x<101;++x){
        size_t i=size_t(y)*w+x;alpha[i]=sel.mask[size_t(y)*101+x];
        // Outside pixels deliberately carry a different desktop color before masking.
        uint32_t source=alpha[i]?0xFF00FF00:0xFFFF0000;
        pixels[i]=maskedPixel(source,alpha[i]);
    }
    std::cout.write(reinterpret_cast<const char*>(alpha.data()),alpha.size());
    std::cout.write(reinterpret_cast<const char*>(pixels.data()),pixels.size()*sizeof(uint32_t));
    return std::cout?0:2;
}
