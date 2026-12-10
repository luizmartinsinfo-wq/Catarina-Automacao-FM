#pragma once
#include <cstddef>
#include <thread>
#include <system_error>
#include <algorithm>

namespace catarina {
// Each callback owns its indexed input/output. No shared Qt objects are mutated.
// All days must pass; no timestamp-only shortcut. The caller participates, and
// at most one additional worker is alive. Return count on success, otherwise
// the first failed index in manifest order (even if the worker finished first).
// On resource exhaustion fall back to the same sequential validation.
template<class Check>
std::size_t firstFailedDay(std::size_t count, Check check, bool parallel=true) {
    auto lane=[&](std::size_t start,std::size_t stride) noexcept {
        for(auto i=start;i<count;i+=stride){
            try { if(!check(i))return i; } catch(...) { return i; }
        }
        return count;
    };
    if(!parallel || count<8 || std::thread::hardware_concurrency()==1)return lane(0,1);
    std::size_t odd=count;
    std::jthread worker;
    try {worker=std::jthread([&]{odd=lane(1,2);});}
    catch(const std::system_error&){return lane(0,1);}
    const auto even=lane(0,2);
    worker.join();
    return std::min(even,odd);
}
}
