// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <chrono>

namespace Vulkan {
struct FrameBudget211 {
    using Ns = std::chrono::nanoseconds;
    unsigned count;
    Ns interval;

    // Allow 1/8 of a display period for jitter, but never present faster
    // than the selected panel or the 120 Hz ceiling.
    static FrameBudget211 fit(Ns elapsed, unsigned requested, unsigned hz) {
        hz=std::clamp(hz,60u,120u);
        const Ns period((1000000000LL+hz-1)/hz);
        if (elapsed<=Ns::zero() || elapsed>std::chrono::milliseconds(150))
            return {1,period};
        const unsigned count=std::clamp<unsigned>((elapsed+period/8)/period,1,requested);
        return {count,std::clamp(elapsed/count,period,Ns(20000000))};
    }
};
}
