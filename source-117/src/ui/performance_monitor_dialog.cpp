#include "performance_monitor_dialog.hpp"
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace catarina::performance {
ProcessSample ProcessSampler::sample(){
        ProcessSample result;
#ifdef Q_OS_WIN
        const auto now=Clock::now();
        FILETIME creation{},exit{},kernel{},user{};
        if(GetProcessTimes(GetCurrentProcess(),&creation,&exit,&kernel,&user)){
            auto units=[](FILETIME t){return (std::uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;};
            const auto ticks=units(kernel)+units(user);
            const double seconds=std::chrono::duration<double>(now-lastTime_).count();
            if(previous_ && seconds>0 && ticks>=*previous_)
                result.cpu=std::clamp(double(ticks-*previous_)/1e7/seconds/std::max(1,QThread::idealThreadCount())*100.0,0.0,100.0);
            previous_=ticks; lastTime_=now;
        }else previous_.reset();
        PROCESS_MEMORY_COUNTERS mem{}; mem.cb=sizeof(mem);
        if(GetProcessMemoryInfo(GetCurrentProcess(),&mem,sizeof(mem)))result.ram=double(mem.WorkingSetSize)/(1024.0*1024.0);
#endif
        return result;
    }
}
