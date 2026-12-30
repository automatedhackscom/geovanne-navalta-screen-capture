#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "face_api.hpp"
#include "tracking_performance.hpp"
#include <opencv2/core.hpp>
#if __has_include(<opencv2/core/ocl.hpp>)
#include <opencv2/core/ocl.hpp>
#define GEO_TRACK_OPENCL 1
#endif
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect.hpp>
#include <opencv2/objdetect/face.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Clock=std::chrono::steady_clock;
thread_local std::string lastError;
struct Target {std::vector<cv::Mat> refs;cv::Mat patch;cv::Rect box;bool visible=false,seen=false;int misses=0;cv::Point velocity{};Clock::time_point lastIdentity{};};
struct Engine {
    cv::Ptr<cv::FaceDetectorYN> detector;
    cv::Ptr<cv::FaceRecognizerSF> recognizer;
    cv::Mat image, faces;
    std::vector<Target> targets;
    GeoTrackConfig cfg{65,55,24,78,1,1,1,50,1,500,960};
    float scale=1;int kind=0, maxSide=960;bool gpu=false;
    int frameW=0,frameH=0;
    GeoTrackPerformance perf{0,5,15};
    geo::tracking::BackendPolicy backend;
    geo::tracking::ResolutionPolicy resolution;
    int rival=0,usedSide=960;
    int budget()const{return std::max(16,1000/perf.fps);}
    GeoTrackWarmup warmup(){
        GeoTrackWarmup out{};bool ready=false;
        if(perf.backend!=0){
#ifdef GEO_TRACK_OPENCL
            try{
                cv::Mat a(416,640,CV_8UC3),b(48,48,CV_8UC3),m;
                cv::randu(a,cv::Scalar::all(0),cv::Scalar::all(255));a(cv::Rect(70,70,48,48)).copyTo(b);
                auto time=[&](auto fn){auto start=Clock::now();fn();return std::max(1,int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count()));};
                cv::matchTemplate(a,b,m,cv::TM_SQDIFF_NORMED);
                for(int i=0;i<3;++i)out.cpuMs+=time([&]{cv::matchTemplate(a,b,m,cv::TM_SQDIFF_NORMED);});
                out.cpuMs/=3;
                cv::ocl::setUseOpenCL(true);
                if(cv::ocl::haveOpenCL()&&cv::ocl::useOpenCL()){
                    auto accelerated=[&]{cv::UMat u,v,z;a.copyTo(u);b.copyTo(v);cv::matchTemplate(u,v,z,cv::TM_SQDIFF_NORMED);z.copyTo(m);};
                    accelerated(); // compile kernels outside the recording clock
                    for(int i=0;i<3;++i){int ms=time(accelerated);out.openclMs+=ms;out.worstMs=std::max(out.worstMs,ms);}
                    out.openclMs/=3;ready=cv::ocl::useOpenCL();
                }
            }catch(const cv::Exception&){ready=false;}
#endif
        }
        backend.initialize(perf.backend,ready,out.cpuMs,out.openclMs,out.worstMs);
#ifdef GEO_TRACK_OPENCL
        if(!backend.enabled())cv::ocl::setUseOpenCL(false);
#endif
        lastScan={};
        for(auto& target:targets)target.lastIdentity={};
        out.selected=backend.enabled();out.fallbacks=backend.fallbacks();return out;
    }
    Clock::time_point lastScan{};
    Engine(const char* detectorPath,const char* recognizerPath){
        if(detectorPath&&*detectorPath){
            detector=cv::FaceDetectorYN::create(detectorPath,"",cv::Size(320,320),0.65f,0.3f,100);
            recognizer=cv::FaceRecognizerSF::create(recognizerPath,"");
            if(!detector||!recognizer)throw std::runtime_error("Could not load AI models.");
        }
    }
    void frame(const uint32_t* pixels,int w,int h){
        if(!pixels||w<2||h<2||int64_t(w)*h>64000000)throw std::runtime_error("Invalid capture frame.");
        frameW=w;frameH=h;cv::Mat bgra(h,w,CV_8UC4,const_cast<uint32_t*>(pixels));
        scale=std::min(1.f,float(maxSide)/std::max(w,h));
        if(scale<1){cv::Mat resized;cv::resize(bgra,resized,cv::Size(),scale,scale,cv::INTER_AREA);cv::cvtColor(resized,image,cv::COLOR_BGRA2BGR);}
        else cv::cvtColor(bgra,image,cv::COLOR_BGRA2BGR);
    }
    int detect(){
        if(!detector)throw std::runtime_error("Face models not loaded.");
        detector->setScoreThreshold(cfg.confidence/100.f);
        detector->setInputSize(image.size());faces.release();detector->detect(image,faces);
        return faces.rows;
    }
    cv::Rect box(int i)const {
        const float* a=faces.ptr<float>(i);
        return cv::Rect(int(a[0]),int(a[1]),std::max(1,int(a[2])),std::max(1,int(a[3]))) & cv::Rect(0,0,image.cols,image.rows);
    }
    GeoFaceBox external(cv::Rect b)const{
        if(b.empty())return {};
        int x=std::clamp(int(b.x/scale),0,frameW-1),y=std::clamp(int(b.y/scale),0,frameH-1);
        return {x,y,std::clamp(int(b.width/scale),1,frameW-x),std::clamp(int(b.height/scale),1,frameH-y)};
    }
    cv::Mat feature(int i){
        if(i<0||i>=faces.rows)throw std::runtime_error("Invalid target.");
        cv::Mat aligned, f;recognizer->alignCrop(image,faces.row(i),aligned);recognizer->feature(aligned,f);
        if(f.empty()||!cv::checkRange(f))throw std::runtime_error("Invalid target feature.");
        return f.clone();
    }
    static cv::Mat patchFrom(const cv::Mat& im,cv::Rect b){
        cv::Mat p;cv::resize(im(b),p,cv::Size(48,48),0,0,cv::INTER_AREA);return p;
    }
    void select(const int* indices,int n){
        if(!indices||n<1||n>8)throw std::runtime_error("Choose 1 to 8 faces.");
        std::vector<Target> next;
        for(int j=0;j<n;++j){int i=indices[j];auto f=feature(i);auto b=box(i);if(b.empty())throw std::runtime_error("Invalid target box.");
            Target t;t.refs.push_back(f);t.patch=patchFrom(image,b);t.box=b;t.visible=t.seen=true;t.lastIdentity=Clock::now();next.push_back(std::move(t));}
        targets=std::move(next);kind=0;lastScan={};
    }
    void objects(const uint32_t* pixels,int w,int h,const GeoFaceBox* boxes,int n){
        if(!boxes||n<1||n>8)throw std::runtime_error("Choose 1 to 8 objects.");
        frame(pixels,w,h);std::vector<Target> next;
        for(int j=0;j<n;++j){auto b=boxes[j];if(b.w<16||b.h<16||b.x<0||b.y<0||int64_t(b.x)+b.w>w||int64_t(b.y)+b.h>h)throw std::runtime_error("Object selection too small or outside frame.");
            cv::Rect q(int(b.x*scale),int(b.y*scale),std::max(4,int(b.w*scale)),std::max(4,int(b.h*scale)));
            q &= cv::Rect(0,0,image.cols,image.rows);if(q.width<4||q.height<4)throw std::runtime_error("Object too small for tracking.");
            Target t;t.patch=patchFrom(image,q);t.refs.push_back(t.patch.clone());t.box=q;t.visible=t.seen=true;next.push_back(std::move(t));}
        targets=std::move(next);kind=1;lastScan={};
    }
    // Multi-scale appearance correlation plus spatial continuity. Global search on loss;
    // ambiguity margin prevents a repeated object pattern from automatically taking over.
    double visual(Target& t,cv::Rect& found,bool global){
        if(t.box.empty()||t.patch.empty())return -1;
        cv::Rect bounds(0,0,image.cols,image.rows),roi=bounds;
        if(!global){int dx=std::max(t.box.width,24),dy=std::max(t.box.height,24);
            roi=cv::Rect(t.box.x+t.velocity.x-dx,t.box.y+t.velocity.y-dy,t.box.width+2*dx,t.box.height+2*dy)&bounds;
            if(roi.empty())roi=bounds;}
        double best=-1,second=-1;cv::Rect winner;
        for(double factor:{0.75,1.0,1.25}){
            int tw=std::max(6,int(t.box.width*factor)),th=std::max(6,int(t.box.height*factor));
            if(tw>roi.width||th>roi.height)continue;
            cv::Mat templ,map;cv::resize(t.patch,templ,cv::Size(tw,th));
            bool accelerated=false;
            #ifdef GEO_TRACK_OPENCL
            if(backend.enabled()){
                try{auto start=Clock::now();cv::UMat a,b,c;image(roi).copyTo(a);templ.copyTo(b);cv::matchTemplate(a,b,c,cv::TM_SQDIFF_NORMED);c.copyTo(map);accelerated=true;gpu=true;
                    backend.observe(int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count()),budget());
                }catch(const cv::Exception&){backend.fail();}
                if(!backend.enabled())cv::ocl::setUseOpenCL(false);
            }
            #endif
            if(!accelerated)cv::matchTemplate(image(roi),templ,map,cv::TM_SQDIFF_NORMED);
            double low;cv::Point pos;cv::minMaxLoc(map,&low,nullptr,&pos,nullptr);double score=1-low;
            if(!std::isfinite(score))continue;
            cv::Rect candidate(pos.x+roi.x,pos.y+roi.y,tw,th);
            cv::Rect suppress(pos.x-tw/2,pos.y-th/2,tw+1,th+1);suppress &= cv::Rect(0,0,map.cols,map.rows);map(suppress).setTo(1.0f);
            double other;cv::minMaxLoc(map,&other,nullptr,nullptr,nullptr);
            second=std::max(second,1-other);
            if(score>best){if(!winner.empty()&&(winner&candidate).area()<std::min(winner.area(),candidate.area())/2)second=std::max(second,best);best=score;winner=candidate;}
            else if((winner&candidate).area()<std::min(winner.area(),candidate.area())/2)second=std::max(second,score);
        }
        if(best-second<(global?0.035:0.015))return -1;
        found=winner;return best;
    }
    GeoTrackResult track(const uint32_t* pixels,int w,int h,bool force,int64_t sourceMs=-1){
        if(targets.empty())throw std::runtime_error("No selected targets.");
        auto start=Clock::now();const auto sampleTime=sourceMs<0?start:Clock::time_point{}+std::chrono::milliseconds(sourceMs+1);
        int oldSide=maxSide;usedSide=std::min(maxSide,std::max(w,h));rival=0;float oldScale=scale;
        frame(pixels,w,h);
        if(oldScale>0&&std::abs(oldScale-scale)>0.001f)for(auto& t:targets){double k=scale/oldScale;t.velocity={};t.box=cv::Rect(int(t.box.x*k),int(t.box.y*k),std::max(1,int(t.box.width*k)),std::max(1,int(t.box.height*k)));}
        GeoTrackResult out{};out.total=int(targets.size());gpu=false;
        auto since=std::chrono::duration_cast<std::chrono::milliseconds>(sampleTime-lastScan).count();
        bool scan=kind==0&&(force||lastScan==Clock::time_point{}||since>=cfg.interval||std::any_of(targets.begin(),targets.end(),[](const Target& t){return !t.visible;}));
        std::vector<cv::Mat> features;std::vector<bool> used;std::vector<cv::Rect> claimed;
        if(scan){detect();lastScan=sampleTime;features.resize(faces.rows);used.resize(faces.rows);}
        for(auto& t:targets){
            cv::Rect found;double best=-1,second=-1;int idx=-1;double confidence=0;
            if(force)t.velocity={};
            if(kind==0&&scan){
                if(cfg.reacquire||t.visible||!t.seen){
                    for(int i=0;i<faces.rows;++i){
                        if(used[i])continue;auto b=box(i);
                        if(b.width/scale<cfg.minSize||b.height/scale<cfg.minSize)continue;
                        if(features[i].empty())features[i]=feature(i);
                        double anchor=recognizer->match(t.refs.front(),features[i],cv::FaceRecognizerSF::FR_COSINE);
                        double score=anchor;
                        for(auto& ref:t.refs)score=std::max(score,recognizer->match(ref,features[i],cv::FaceRecognizerSF::FR_COSINE));
                        // Keep the original anchor involved to limit reference drift.
                        if(anchor<cfg.similarity/100.0-0.12||!std::isfinite(score))continue;
                        if(score>best){second=best;best=score;idx=i;}else second=std::max(second,score);
                    }
                    if(idx>=0&&geo::tracking::identityCertain(best,second,cfg.similarity,perf.margin)){
                        found=box(idx);used[idx]=true;confidence=faces.at<float>(idx,14);t.lastIdentity=sampleTime;
                        if(cfg.multiAngle&&best>=std::max(0.72,cfg.similarity/100.0+0.08)&&t.refs.size()<6){
                            double nearest=-1;for(auto& ref:t.refs)nearest=std::max(nearest,recognizer->match(ref,features[idx],cv::FaceRecognizerSF::FR_COSINE));
                            if(nearest<0.96)t.refs.push_back(features[idx].clone());
                        }
                        t.patch=patchFrom(image,found);
                    }
                    // Short continuity recovery only when a strong local visual match still exists.
                    // A scene cut always requires a fresh identity match.
                    if(found.empty()&&!force&&t.visible&&cfg.occlusion&&cfg.lostMs>0&&best<cfg.similarity/100.0&&
                        t.lastIdentity!=Clock::time_point{}&&sampleTime>=t.lastIdentity&&
                        std::chrono::duration_cast<std::chrono::milliseconds>(sampleTime-t.lastIdentity).count()<=cfg.lostMs){
                        cv::Rect candidate;double v=visual(t,candidate,false);
                        if(v>=std::max(0.90,cfg.objectScore/100.0)){found=candidate;best=v;}
                    }
                }
            }else if(t.visible||cfg.reacquire||!t.seen){
                bool global=!t.visible||force;
                best=visual(t,found,global);
                double threshold=kind==0?std::max(0.90,cfg.objectScore/100.0):cfg.objectScore/100.0;
                if(best<threshold)found={};
                if(found.empty()&&!global&&kind==1&&cfg.reacquire){best=visual(t,found,true);if(best<threshold)found={};}
                confidence=std::max(0.0,best);
                if(!found.empty()&&kind==1){
                    auto candidate=patchFrom(image,found);double anchor=cv::norm(candidate,t.refs.front(),cv::NORM_L1)/(48.0*48*3*255);
                    if(anchor>0.24)found={}; // avoid appearance drift
                    else if(best>0.94&&anchor<0.12)cv::addWeighted(t.patch,0.94,candidate,0.06,0,t.patch);
                }
            }
            rival=std::max(rival,int(std::clamp(second,0.0,1.0)*100));
            for(auto b:claimed)if(!found.empty()&&(b&found).area()>0.65*std::min(b.area(),found.area()))found={};
            t.visible=!found.empty();if(t.visible){t.velocity=cv::Point((found.x-t.box.x)/2,(found.y-t.box.y)/2);t.seen=true;t.misses=0;t.box=found;claimed.push_back(found);++out.matched;
                auto b=external(found);if(!out.bounds.w)out.bounds=b;else{int x=std::min(out.bounds.x,b.x),y=std::min(out.bounds.y,b.y);out.bounds={x,y,std::max(out.bounds.x+out.bounds.w,b.x+b.w)-x,std::max(out.bounds.y+out.bounds.h,b.y+b.h)-y};}}
            else ++t.misses;
            out.similarity=std::max(out.similarity,int(std::clamp(best,0.0,1.0)*100));out.confidence=std::max(out.confidence,int(std::clamp(confidence,0.0,1.0)*100));
        }
        out.scanMs=int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count());out.backend=gpu?1:0;
        maxSide=resolution.update(oldSide,cfg.maxSide,out.scanMs,budget(),cfg.adaptive!=0);
        return out;
    }
    std::string save(){
        cv::FileStorage f("profile.yml",cv::FileStorage::WRITE|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_YAML);
        f<<"version"<<1<<"kind"<<kind<<"targets"<<"[";
        for(auto& t:targets){f<<"{"<<"patch"<<t.patch<<"box"<<"["<<t.box.x<<t.box.y<<t.box.width<<t.box.height<<"]"<<"scale"<<scale<<"refs"<<"[";for(auto& r:t.refs)f<<r;f<<"]"<<"}";}
        f<<"]";return f.releaseAndGetString();
    }
    void load(const std::string& data){
        cv::FileStorage f(data,cv::FileStorage::READ|cv::FileStorage::MEMORY);
        if(!f.isOpened()||int(f["version"])!=1)throw std::runtime_error("Invalid target profile.");
        int type=int(f["kind"]);if(type<0||type>1||(type==0&&!detector))throw std::runtime_error("Profile type mismatch.");
        auto nodes=f["targets"];if(nodes.size()<1||nodes.size()>8)throw std::runtime_error("Invalid target count.");
        std::vector<Target> next;float savedScale=1;
        for(auto n:nodes){Target t;n["patch"]>>t.patch;auto b=n["box"];if(b.size()!=4||t.patch.size()!=cv::Size(48,48)||t.patch.type()!=CV_8UC3)throw std::runtime_error("Invalid profile patch.");
            t.box={int(b[0]),int(b[1]),int(b[2]),int(b[3])};savedScale=float(n["scale"]);
            if(t.box.x<0||t.box.y<0||t.box.width<4||t.box.height<4||t.box.width>8192||t.box.height>8192||!(savedScale>0&&savedScale<=1))throw std::runtime_error("Invalid profile geometry.");
            auto refs=n["refs"];if(refs.size()<1||refs.size()>6)throw std::runtime_error("Invalid profile references.");
            for(auto r:refs){cv::Mat m;r>>m;if(m.empty()||!cv::checkRange(m)||(type==1?(m.size()!=cv::Size(48,48)||m.type()!=CV_8UC3):(m.type()!=CV_32F||m.total()!=128)))throw std::runtime_error("Invalid profile reference.");t.refs.push_back(m);}
            next.push_back(std::move(t));}
        targets=std::move(next);kind=type;scale=savedScale;lastScan={};
    }
};
template<class F> int guarded(F f){try{lastError.clear();return f();}catch(const std::exception& e){lastError=e.what();return -1;}catch(...){lastError="Unknown AI error.";return -1;}}
}
#ifdef _WIN32
#define GEO_EXPORT extern "C" __declspec(dllexport)
#else
#define GEO_EXPORT extern "C"
#endif
GEO_EXPORT const char* geo_face_error(){return lastError.c_str();}
GEO_EXPORT void* geo_face_create(const char* d,const char* r){
    try{lastError.clear();return new Engine(d,r);}catch(const std::exception& e){lastError=e.what();return nullptr;}catch(...){lastError="Unknown model initialization error.";return nullptr;}
}
GEO_EXPORT void geo_face_destroy(void* p){delete static_cast<Engine*>(p);}
GEO_EXPORT int geo_face_detect(void* p,const uint32_t* pixels,int w,int h,GeoFaceBox* boxes,int cap){
    return guarded([&]{auto& e=*static_cast<Engine*>(p);e.frame(pixels,w,h);int n=e.detect(),out=0;
        for(int i=0;i<n&&out<cap;++i){auto b=e.external(e.box(i)); // retain detector indices for legacy/picker ABI (no filtering at selection)
            boxes[out++]=b;}return out;});
}
GEO_EXPORT int geo_face_select(void* p,int i){return guarded([&]{static_cast<Engine*>(p)->select(&i,1);return 1;});}
GEO_EXPORT int geo_face_match(void* p,const uint32_t* pixels,int w,int h){return guarded([&]{return static_cast<Engine*>(p)->track(pixels,w,h,true).matched>0?1:0;});}
GEO_EXPORT int geo_track_configure(void* p,const GeoTrackConfig* c){return guarded([&]{if(!c||c->confidence<10||c->confidence>99||c->similarity<20||c->similarity>99||c->minSize<16||c->minSize>128||c->objectScore<40||c->objectScore>99||c->interval<16||c->interval>1000||c->lostMs<0||c->lostMs>3000||c->maxSide<480||c->maxSide>1600)throw std::runtime_error("Invalid tracking config.");auto& e=*static_cast<Engine*>(p);e.cfg=*c;e.maxSide=c->maxSide;return 1;});}
GEO_EXPORT int geo_track_select(void* p,const int* i,int n){return guarded([&]{static_cast<Engine*>(p)->select(i,n);return 1;});}
GEO_EXPORT int geo_track_objects(void* p,const uint32_t* pixels,int w,int h,const GeoFaceBox* b,int n){return guarded([&]{static_cast<Engine*>(p)->objects(pixels,w,h,b,n);return 1;});}
GEO_EXPORT int geo_track_match(void* p,const uint32_t* pixels,int w,int h,int force,GeoTrackResult* r){return guarded([&]{if(!r)throw std::runtime_error("Missing result.");*r=static_cast<Engine*>(p)->track(pixels,w,h,force!=0);return 1;});}
GEO_EXPORT int geo_track_profile(void* p,int write,char* buf,int capacity){return guarded([&]{auto& e=*static_cast<Engine*>(p);
    if(write){auto data=e.save();if(!buf)return int(data.size());if(capacity<int(data.size()))throw std::runtime_error("Profile buffer too small.");std::memcpy(buf,data.data(),data.size());return int(data.size());}
    if(!buf||capacity<1||capacity>4*1024*1024)throw std::runtime_error("Invalid profile size.");
    e.load(std::string(buf,capacity));return 1;});}

GEO_EXPORT int geo_track_performance_v154(void* p,const GeoTrackPerformance* config){
    return guarded([&]{if(!config||config->backend<0||config->backend>2||config->margin<0||config->margin>25||
        (config->fps!=15&&config->fps!=30&&config->fps!=60))throw std::runtime_error("Invalid performance settings.");
        auto& e=*static_cast<Engine*>(p);e.perf=*config;
#ifdef GEO_TRACK_OPENCL
        cv::ocl::setUseOpenCL(false);
#endif
        return 1;});
}
GEO_EXPORT int geo_track_warmup_v154(void* p,GeoTrackWarmup* out){
    return guarded([&]{if(!out)throw std::runtime_error("Missing warmup result.");*out=static_cast<Engine*>(p)->warmup();return 1;});
}
GEO_EXPORT int geo_track_match_v154(void* p,const uint32_t* pixels,int w,int h,int force,int64_t sourceMs,GeoTrackResult154* out){
    return guarded([&]{if(!out||sourceMs<0||sourceMs>24LL*60*60*1000)throw std::runtime_error("Invalid source timestamp or result.");
        auto& e=*static_cast<Engine*>(p);out->base=e.track(pixels,w,h,force!=0,sourceMs);out->inferenceSide=e.usedSide;out->fallbacks=e.backend.fallbacks();out->rival=e.rival;return 1;});
}
