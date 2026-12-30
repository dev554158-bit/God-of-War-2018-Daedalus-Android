// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "driver_cache_file.h"
#include <atomic>
#include <cstdio>

namespace Gow181 {
inline bool checkpoint{};
inline bool Room(std::size_t bytes) {
    return Vulkan::DriverCacheFile::Fits(bytes) && Vulkan::DriverCacheFile::MemoryAvailable(bytes);
}
inline std::atomic<bool> enabled{};
inline std::atomic<unsigned> reused{}, required{}, errors{};

// Successful probes already own the real pipeline. Retry exactly once only
// for COMPILE_REQUIRED. Propagate device loss and OOM to the usual handler.
template<class Info,class Flag,class Result,class Create,class Reset>
auto Missing(const Info& info, Flag flag, Result needed, Create create, Reset reset) {
    if (!enabled.load(std::memory_order_relaxed) || bool(info.flags & flag))
        return create(info);
    auto probe=info;
    probe.flags |= flag;
    auto value=create(probe);
    if (value.result!=needed) {
        if (static_cast<int>(value.result)==0) ++reused;
        else ++errors;
        return value;
    }
    ++required;
    reset();
    return create(info);
}
inline void Report(){
    if (enabled) std::fprintf(stderr,"GOW181 noCompile=%u required=%u errors=%u\n",
        reused.load(),required.load(),errors.load());
}
}
