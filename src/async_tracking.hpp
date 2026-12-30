#pragma once
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>
namespace geo::tracking {
struct CaptureSample {int slot=0;int64_t captured=0;std::vector<uint32_t> pixels;};
class CaptureQueue {
    const size_t cap_;mutable std::mutex mutex_;std::condition_variable cv_;
    std::deque<CaptureSample> q_;bool done_=false;int dropped_=0,high_=0,last_=-1;
public:
    CaptureQueue(size_t bytes,int fps,int maxAgeMs):cap_(std::max<size_t>(1,std::min({size_t(24),size_t(std::max(1,(fps*maxAgeMs+999)/1000)),bytes?size_t(96ull*1024*1024/bytes):size_t(1)}))){}
    bool push(CaptureSample sample){
        std::lock_guard<std::mutex> l(mutex_);if(done_||sample.slot<=last_)return false;last_=sample.slot;
        if(q_.size()>=cap_){q_.pop_front();++dropped_;}
        q_.push_back(std::move(sample));high_=std::max(high_,int(q_.size()));cv_.notify_one();return true;
    }
    bool pop(CaptureSample& sample){
        std::unique_lock<std::mutex> l(mutex_);cv_.wait(l,[&]{return done_||!q_.empty();});
        if(q_.empty())return false;
        sample=std::move(q_.front());q_.pop_front();return true;
    }
    void finish(){std::lock_guard<std::mutex> l(mutex_);done_=true;cv_.notify_all();}
    int dropped()const{std::lock_guard<std::mutex> l(mutex_);return dropped_;}
    int highwater()const{std::lock_guard<std::mutex> l(mutex_);return high_;}
    int depth()const{std::lock_guard<std::mutex> l(mutex_);return int(q_.size());}
    size_t capacity()const{return cap_;}
};
struct CaptureThread {
    std::atomic<bool> stop{false};std::thread thread;
    void join(){stop=true;if(thread.joinable())thread.join();}
    ~CaptureThread(){join();}
};
}
