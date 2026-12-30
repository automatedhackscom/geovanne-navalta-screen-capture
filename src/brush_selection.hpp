#pragma once
#include "region_selector.hpp"
#include <array>
#include <bitset>
#include <deque>
#include <limits>
#include <stdexcept>
#include <utility>

namespace geo::region {
// A pixel-center capsule, not a closed polygon. Each scanline is the union
// of the two endpoint disks and the straight strip between them.
template<class SpanFn>
void brushCapsule(Point a,Point b,int radius,Rect bounds,SpanFn span) {
    radius=std::clamp(radius,1,512);
    const double dx=double(b.x)-a.x,dy=double(b.y)-a.y,len=std::hypot(dx,dy);
    const double nx=len? -dy*radius/len:0,ny=len? dx*radius/len:0;
    const std::array<double,4> xs{a.x+nx,b.x+nx,b.x-nx,a.x-nx};
    const std::array<double,4> ys{a.y+ny,b.y+ny,b.y-ny,a.y-ny};
    int top=std::max(bounds.top,std::min(a.y,b.y)-radius);
    int bottom=std::min(bounds.bottom,std::max(a.y,b.y)+radius+1);
    for(int y=top;y<bottom;++y){
        double lo=std::numeric_limits<double>::infinity(),hi=-lo;
        auto add=[&](double x){lo=std::min(lo,x);hi=std::max(hi,x);};
        for(auto p:{a,b}){
            double v=double(y)-p.y;
            if(std::abs(v)<=radius){double h=std::sqrt(std::max(0.0,double(radius)*radius-v*v));add(p.x-h);add(p.x+h);}
        }
        if(len>0)for(int i=0;i<4;++i){
            int j=(i+1)%4;double u=ys[i],v=ys[j];
            if(y<std::min(u,v)-1e-8||y>std::max(u,v)+1e-8)continue;
            if(std::abs(u-v)<1e-8){add(xs[i]);add(xs[j]);}
            else add(xs[i]+(y-u)*(xs[j]-xs[i])/(v-u));
        }
        if(lo<=hi){
            int left=std::max(bounds.left,int(std::ceil(lo-1e-8)));
            int right=std::min(bounds.right,int(std::floor(hi+1e-8))+1);
            if(left<right)span(y,left,right);
        }
    }
}

struct BrushSelection { Rect rect{}; std::vector<uint8_t> mask; };
class BrushModel {
    static constexpr int tileSize=64;
    static constexpr size_t maxUndoBytes=32*1024*1024,maxUndoSteps=32;
    // Keep erased pixels separate from the binary capture mask. Intentional
    // holes survive future automatic fills, and are restored by Undo.
    struct Tile {
        size_t id;
        std::array<uint8_t,tileSize*tileSize> before{};
        std::bitset<tileSize*tileSize> erasedBefore{};
    };
    enum class Edit { Paint, Erase, Fill, Clear };
    using Change=std::vector<Tile>;
    Rect bounds_{};
    int w_=0,h_=0,tilesX_=0,radius_=48,strokeRadius_=48;
    std::vector<uint8_t> mask_;
    std::vector<bool> erased_;
    std::vector<uint8_t> seen_;
    std::deque<Change> history_;
    Change current_;
    size_t historyBytes_=0,selected_=0;
    bool drawing_=false,erase_=false,undoable_=true,changed_=false;
    Point previous_{};
    void forgetOldest(){
        historyBytes_-=history_.front().size()*sizeof(Tile);history_.pop_front();
    }
    void snapshot(size_t id){
        if(!undoable_||seen_[id])return;
        seen_[id]=1;
        while(!history_.empty()&&historyBytes_+(current_.size()+1)*sizeof(Tile)>maxUndoBytes)forgetOldest();
        if((current_.size()+1)*sizeof(Tile)>maxUndoBytes){
            Change().swap(current_);history_.clear();historyBytes_=0;undoable_=false;return;
        }
        Tile tile{};tile.id=id;
        int x=int(id%tilesX_)*tileSize,y=int(id/tilesX_)*tileSize;
        int cw=std::min(tileSize,w_-x),ch=std::min(tileSize,h_-y);
        for(int r=0;r<ch;++r){
            auto offset=size_t(y+r)*w_+x;
            std::copy_n(mask_.data()+offset,cw,tile.before.data()+r*tileSize);
            for(int c=0;c<cw;++c)tile.erasedBefore[r*tileSize+c]=erased_[offset+c];
        }
        current_.push_back(std::move(tile));
    }
    void changeSpan(int y,int l,int r,Edit edit){
        y-=bounds_.top;l-=bounds_.left;r-=bounds_.left;
        auto offset=size_t(y)*w_;
        auto row=mask_.data()+offset;
        for(int x=l;x<r;){
            int end=std::min(r,(x/tileSize+1)*tileSize);
            bool snapped=false;
            for(int j=x;j<end;++j){
                size_t i=offset+j;
                const bool wasErased=erased_[i];
                // Deliberate erasures are not silently painted back by fill.
                if(edit==Edit::Fill&&wasErased)continue;
                uint8_t value=(edit==Edit::Paint||edit==Edit::Fill)?255:0;
                bool excluded=edit==Edit::Erase&&(wasErased||row[j]!=0);
                if(row[j]==value&&wasErased==excluded)continue;
                if(!snapped){snapshot(size_t(y/tileSize)*tilesX_+x/tileSize);snapped=true;}
                if(row[j]!=value){if(value)++selected_;else --selected_;row[j]=value;}
                erased_[i]=excluded;changed_=true;
            }
            x=end;
        }
    }
    Rect paintedBounds()const{
        if(!selected_)return {};
        int l=w_,r=0,t=h_,b=0;
        for(int y=0;y<h_;++y){
            auto row=mask_.data()+size_t(y)*w_;
            auto first=std::find(row,row+w_,uint8_t(255));
            if(first==row+w_)continue;
            int end=w_;while(!row[end-1])--end;
            l=std::min(l,int(first-row));r=std::max(r,end);t=std::min(t,y);b=y+1;
        }
        return {bounds_.left+l,bounds_.top+t,bounds_.left+r,bounds_.top+b};
    }
    // Flood only unpainted pixels reachable from any edge of the tight
    // bounding box. The remaining background is enclosed by painted
    // strokes. Mark whole horizontal runs before queueing, so each
    // background pixel is visited once and no recursion is needed.
    // A desktop edge never substitutes for a drawn boundary.
    void fillEnclosed(){
        const Rect r=paintedBounds();
        if(r.empty()||r.width()<3||r.height()<3)return;
        const int w=r.width(),h=r.height(),ox=r.left-bounds_.left,oy=r.top-bounds_.top;
        std::vector<uint8_t> outside(size_t(w)*h,0);
        struct Run{int y,l,r;};
        std::deque<Run> pending;
        auto freePixel=[&](int x,int y){
            return !outside[size_t(y)*w+x]&&!mask_[size_t(oy+y)*w_+ox+x];
        };
        auto seed=[&](int x,int y){
            if(!freePixel(x,y))return;
            int l=x,e=x+1;
            while(l>0&&freePixel(l-1,y))--l;
            while(e<w&&freePixel(e,y))++e;
            auto start=outside.begin()+size_t(y)*w+l;
            std::fill_n(start,e-l,uint8_t(1));
            pending.push_back({y,l,e});
        };
        for(int x=0;x<w;++x){seed(x,0);seed(x,h-1);}
        for(int y=1;y<h-1;++y){seed(0,y);seed(w-1,y);}
        while(!pending.empty()){
            auto run=pending.front();pending.pop_front();
            for(int y:{run.y-1,run.y+1}){
                if(y<0||y>=h)continue;
                for(int x=run.l;x<run.r;++x)if(freePixel(x,y))seed(x,y);
            }
        }
        for(int y=0;y<h;++y){
            int x=0;
            while(x<w){
                while(x<w&&(outside[size_t(y)*w+x]||mask_[size_t(oy+y)*w_+ox+x]))++x;
                int l=x;
                while(x<w&&!outside[size_t(y)*w+x]&&!mask_[size_t(oy+y)*w_+ox+x])++x;
                if(l<x)changeSpan(r.top+y,r.left+l,r.left+x,Edit::Fill);
            }
        }
    }
    Point clamp(Point p)const{
        return {std::clamp(p.x,bounds_.left,bounds_.right-1),std::clamp(p.y,bounds_.top,bounds_.bottom-1)};
    }
    void line(Point a,Point b){
        brushCapsule(a,b,strokeRadius_,bounds_,[&](int y,int l,int r){changeSpan(y,l,r,erase_?Edit::Erase:Edit::Paint);});
    }
    void beginChange(){current_.clear();std::fill(seen_.begin(),seen_.end(),0);undoable_=true;changed_=false;}
    void commitChange(){
        if(undoable_&&!current_.empty()){
            while(history_.size()>=maxUndoSteps)forgetOldest();
            historyBytes_+=current_.size()*sizeof(Tile);history_.push_back(std::move(current_));
        }
        current_.clear();
    }
    void restore(const Change& change){
        for(const auto& tile:change){
            int x=int(tile.id%tilesX_)*tileSize,y=int(tile.id/tilesX_)*tileSize;
            int cw=std::min(tileSize,w_-x),ch=std::min(tileSize,h_-y);
            for(int r=0;r<ch;++r)for(int c=0;c<cw;++c){
                auto i=size_t(y+r)*w_+x+c;
                auto& dst=mask_[i];auto src=tile.before[r*tileSize+c];
                erased_[i]=tile.erasedBefore[r*tileSize+c];
                if(dst!=src){if(src)++selected_;else --selected_;dst=src;}
            }
        }
    }
public:
    void reset(Rect b,int radius=48){
        if(b.empty()||b.width()>32767||b.height()>32767||int64_t(b.width())*b.height()>64'000'000)
            throw std::runtime_error("Brush selection exceeds supported desktop dimensions.");
        release();bounds_=b;w_=b.width();h_=b.height();radius_=std::clamp(radius,8,512);
        tilesX_=(w_+tileSize-1)/tileSize;
        mask_.assign(size_t(w_)*h_,0);
        erased_.assign(mask_.size(),false);
        seen_.assign(size_t(tilesX_)*((h_+tileSize-1)/tileSize),0);
    }
    void release(){std::vector<uint8_t>().swap(mask_);std::vector<bool>().swap(erased_);std::vector<uint8_t>().swap(seen_);history_.clear();Change().swap(current_);historyBytes_=selected_=0;drawing_=false;bounds_={};w_=h_=tilesX_=0;}
    int radius()const{return radius_;}
    void resize(int delta){if(!drawing_)radius_=std::clamp(radius_+delta,8,512);}
    bool drawing()const{return drawing_;}
    bool canUndo()const{return !drawing_&&!history_.empty();}
    size_t selected()const{return selected_;}
    const std::vector<uint8_t>& pixels()const{return mask_;}
    void begin(Point p,bool erase){if(drawing_||mask_.empty())return;beginChange();drawing_=true;erase_=erase;strokeRadius_=radius_;previous_=clamp(p);line(previous_,previous_);}
    void move(Point p){if(!drawing_)return;p=clamp(p);if(p==previous_)return;line(previous_,p);previous_=p;}
    void end(){
        if(!drawing_)return;
        // Auto-fill only after a changed paint stroke, never after erasing.
        // The outline and its automatic interior are one Undo transaction.
        if(!erase_&&changed_)fillEnclosed();
        // An entirely erased selection is a fresh canvas. Do not leave
        // stale exclusions that would punch holes in a later new shape.
        if(erase_&&changed_&&!selected_)
            for(int y=0;y<h_;++y)changeSpan(bounds_.top+y,bounds_.left,bounds_.right,Edit::Clear);
        drawing_=false;commitChange();
    }
    bool undo(){if(!canUndo())return false;restore(history_.back());historyBytes_-=history_.back().size()*sizeof(Tile);history_.pop_back();return true;}
    void clear(){
        if(drawing_||mask_.empty())return;
        beginChange();for(int y=0;y<h_;++y)changeSpan(bounds_.top+y,bounds_.left,bounds_.right,Edit::Clear);commitChange();
    }
    Rect selectionBounds()const{
        if(drawing_)return {};
        const Rect rect=paintedBounds();
        return rect.isValid(kMinSize)?rect:Rect{};
    }
    BrushSelection exportSelection()const{
        auto rect=selectionBounds();if(rect.empty())return {};
        BrushSelection result;result.rect=rect;result.mask.resize(size_t(rect.width())*rect.height());
        int l=rect.left-bounds_.left,t=rect.top-bounds_.top;
        for(int y=0;y<rect.height();++y)std::copy_n(mask_.data()+size_t(y+t)*w_+l,rect.width(),result.mask.data()+size_t(y)*rect.width());
        return result;
    }
};
}
