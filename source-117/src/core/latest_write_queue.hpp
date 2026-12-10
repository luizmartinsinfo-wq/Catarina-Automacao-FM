#pragma once
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
namespace catarina {
// Single writer, latest complete pending snapshot replaces older waiting ones.
// For derived files only; official transactions must not be coalesced.
template<class Snapshot,class Result> class LatestWriteQueue {
public:
    using Writer=std::function<Result(const Snapshot&)>;
    struct Completion{std::uint64_t sequence;Result result;};
    explicit LatestWriteQueue(Writer writer):writer_(std::move(writer)){}
    ~LatestWriteQueue(){
        {std::lock_guard lock(mutex_);stopping_=true;}
        changed_.notify_all();if(thread_.joinable())thread_.join();
    }
    LatestWriteQueue(const LatestWriteQueue&)=delete;
    LatestWriteQueue& operator=(const LatestWriteQueue&)=delete;
    std::uint64_t submit(Snapshot snapshot){
        std::lock_guard lock(mutex_);
        if(!thread_.joinable())thread_=std::thread([this]{run();});
        const auto seq=++submitted_;pending_.emplace(Job{seq,std::move(snapshot)});
        changed_.notify_all();return seq;
    }
    bool busy()const{std::lock_guard lock(mutex_);return running_||pending_.has_value();}
    std::optional<Completion> latest()const{std::lock_guard lock(mutex_);return completed_;}
    std::optional<Completion> flush(){std::unique_lock lock(mutex_);changed_.wait(lock,[this]{return !running_&&!pending_;});return completed_;}
private:
    struct Job{std::uint64_t sequence;Snapshot snapshot;};
    void run(){for(;;){
        std::unique_lock lock(mutex_);changed_.wait(lock,[this]{return stopping_||pending_.has_value();});
        if(!pending_&&stopping_)return;
        auto job=std::move(*pending_);pending_.reset();running_=true;lock.unlock();
        auto result=writer_(job.snapshot);
        lock.lock();completed_.emplace(Completion{job.sequence,std::move(result)});running_=false;lock.unlock();changed_.notify_all();
    }}
    Writer writer_;mutable std::mutex mutex_;std::condition_variable changed_;std::thread thread_;
    std::optional<Job> pending_;std::optional<Completion> completed_;std::uint64_t submitted_=0;bool running_=false,stopping_=false;
};
}
