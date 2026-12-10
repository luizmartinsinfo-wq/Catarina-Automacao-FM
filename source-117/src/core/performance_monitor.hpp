#pragma once
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstddef>

namespace catarina::performance {
// GUI thread only. Constant storage; no allocation, disk I/O or audio callbacks.
enum class Operation : std::size_t { Playlist, Forecast, Save, Sync, Tts, Voices, Devices, Refresh, Fixed, Heartbeat, ManualEdit, MusicRules, NowPlaying, MarkerForecast, TxtSnapshot, BackupSchedule, Count };
inline constexpr std::size_t count=static_cast<std::size_t>(Operation::Count);
inline constexpr std::size_t historyCapacity=32;
using Clock=std::chrono::steady_clock;
inline constexpr double slowThresholdMs=250.0;
struct Stats { std::uint64_t samples=0, slow=0; double last=0, mean=0, max=0; };
struct Event { Operation op{}; double milliseconds=0; double secondsSinceStart=0; };
struct HeartbeatWindow { double delayMs=0; std::array<double,count> peaks{}; };
class Monitor {
public:
    void record(Operation op,double ms,Clock::time_point now=Clock::now()) noexcept {
        const auto i=static_cast<std::size_t>(op);
        if(i>=count || !(ms>=0) || ms>1e12)return;
        if(op!=Operation::Heartbeat)peaks_[i]=std::max(peaks_[i],ms);
        auto& s=stats_[i]; ++s.samples; s.last=ms; s.mean+=(ms-s.mean)/static_cast<double>(s.samples); s.max=std::max(s.max,ms);
        if(ms>=slowThresholdMs){++s.slow; events_[next_]={op,ms,uptime(now)}; next_=(next_+1)%historyCapacity; size_=std::min(size_+1,historyCapacity);}
    }
    void startHeartbeat(Clock::time_point now=Clock::now()) noexcept { previous_=now; heartbeatStarted_=true; peaks_={}; }
    HeartbeatWindow heartbeat(Clock::time_point now=Clock::now()) noexcept {
        HeartbeatWindow window;
        if(heartbeatStarted_){
            window.delayMs=std::max(0.0,std::chrono::duration<double,std::milli>(now-previous_).count()-1000.0);
            window.peaks=peaks_;
            record(Operation::Heartbeat,window.delayMs,now);
        }
        startHeartbeat(now);
        return window;
    }
    const Stats& stats(Operation op) const noexcept {return stats_[static_cast<std::size_t>(op)];}
    std::size_t eventCount()const noexcept{return size_;}
    Event newest(std::size_t index)const noexcept{return index<size_?events_[(next_+historyCapacity-1-index)%historyCapacity]:Event{};}
    double uptime(Clock::time_point now=Clock::now())const noexcept{return std::max(0.0,std::chrono::duration<double>(now-start_).count());}
private:
    Clock::time_point start_=Clock::now(),previous_{};
    bool heartbeatStarted_=false;
    std::array<Stats,count> stats_{};
    std::array<double,count> peaks_{};
    std::array<Event,historyCapacity> events_{};
    std::size_t next_=0,size_=0;
};
class Scope {
public:
    Scope(Monitor& monitor,Operation op,bool enabled=true)noexcept:monitor_(enabled?&monitor:nullptr),op_(op),start_(enabled?Clock::now():Clock::time_point{}){}
    ~Scope(){if(monitor_){const auto now=Clock::now();monitor_->record(op_,std::chrono::duration<double,std::milli>(now-start_).count(),now);}}
    Scope(const Scope&)=delete; Scope& operator=(const Scope&)=delete;
private: Monitor* monitor_; Operation op_; Clock::time_point start_;
};
}
