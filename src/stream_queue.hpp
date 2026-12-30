#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <deque>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <stdexcept>
namespace geo::region {
// Bounded capture queue. Each entry carries its exact CFR slot. The consumer
// repeats the previous frame for missing slots; it never retroactively samples
// the screen or grows a raw-frame file.
inline size_t streamQueueCapacity(size_t frameBytes) {
    if (!frameBytes || frameBytes > 256ull*1024*1024)
        throw std::runtime_error("Selected frame exceeds the capture memory limit.");
    return std::clamp<size_t>((96ull*1024*1024)/frameBytes,1,12);
}
struct StreamFrame { int slot; std::vector<uint32_t> pixels; };
class StreamQueue {
    std::mutex mutex_; std::condition_variable ready_;
    std::deque<StreamFrame> queue_;
    std::vector<uint32_t> reusable_;
    const size_t capacity_;
    bool done_=false,aborted_=false;
    size_t max_=0,dropped_=0;
public:
    explicit StreamQueue(size_t frameBytes):capacity_(streamQueueCapacity(frameBytes)){}
    // Single producer: only the consumer removes entries between this check
    // and push, so a ready slot cannot become full except on abort.
    bool hasRoom(){std::lock_guard<std::mutex> lock(mutex_);return !done_&&!aborted_&&queue_.size()<capacity_;}
    // Recycle one consumed frame allocation; bounded independently of queue.
    std::vector<uint32_t> takeBuffer(){
        std::lock_guard<std::mutex> lock(mutex_);std::vector<uint32_t> out;out.swap(reusable_);return out;
    }
    void recycle(std::vector<uint32_t>&& pixels){
        if(pixels.empty())return;
        std::lock_guard<std::mutex> lock(mutex_);
        if(!aborted_&&reusable_.empty())reusable_.swap(pixels);
    }
    bool push(int slot,std::vector<uint32_t>&& pixels) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(done_||aborted_)return false;
        if(queue_.size()>=capacity_){++dropped_;return false;}
        queue_.push_back({slot,std::move(pixels)});max_=std::max(max_,queue_.size());
        ready_.notify_one();return true;
    }
    bool pop(StreamFrame& frame) {
        std::unique_lock<std::mutex> lock(mutex_);
        ready_.wait(lock,[&]{return aborted_||done_||!queue_.empty();});
        if(aborted_||queue_.empty())return false;
        frame=std::move(queue_.front());queue_.pop_front();return true;
    }
    void finish(){std::lock_guard<std::mutex> lock(mutex_);done_=true;ready_.notify_all();}
    void abort(){std::lock_guard<std::mutex> lock(mutex_);aborted_=true;queue_.clear();std::vector<uint32_t>().swap(reusable_);ready_.notify_all();}
    bool aborted(){std::lock_guard<std::mutex> lock(mutex_);return aborted_;}
    size_t highWater(){std::lock_guard<std::mutex> lock(mutex_);return max_;}
    size_t dropped(){std::lock_guard<std::mutex> lock(mutex_);return dropped_;}
    size_t capacity()const{return capacity_;}
};
}
