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
    BrushModel brush;brush.reset({0,0,320,200},8);
    for(int cx:{70,250}){
        brush.begin({cx+50,100},false);
        for(int i=1;i<=96;++i){
            const double a=6.28318530717958647692*i/96;
            brush.move({cx+int(std::lround(50*std::cos(a))),100+int(std::lround(50*std::sin(a)))});
        }
        brush.end();
    }
    auto selected=brush.exportSelection();
    if(selected.rect!=Rect{12,42,309,159})return 1;
    const int w=evenPad(selected.rect.width()),h=evenPad(selected.rect.height());
    if(w!=298||h!=118)return 2;
    std::vector<uint8_t> mask(size_t(w)*h,0);
    std::vector<uint32_t> frame(size_t(w)*h,0);
    for(int y=0;y<selected.rect.height();++y)for(int x=0;x<selected.rect.width();++x){
        size_t i=size_t(y)*w+x;
        mask[i]=selected.mask[size_t(y)*selected.rect.width()+x];
        // Simulated original desktop content: distinct colors inside each
        // circle and red sentinel everywhere else, never in encoded exterior.
        uint32_t source=0xFFFF0000;
        if(mask[i])source=x<149?0xFF00FF00:0xFF00FFFF;
        frame[i]=maskedPixel(source,mask[i]);
    }
    std::cout.write(reinterpret_cast<const char*>(mask.data()),mask.size());
    std::cout.write(reinterpret_cast<const char*>(frame.data()),frame.size()*sizeof(uint32_t));
    return std::cout?0:3;
}
