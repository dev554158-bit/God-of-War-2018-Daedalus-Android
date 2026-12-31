// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>

namespace Gow198 {
// A reservation can be used again only after the final read was recorded.
// Keep the original capacity when servicing a smaller dispatch.
template<class Ref>
struct Scratch {
    using Size = std::uint64_t;
    Ref slot{};
    Size tick{}, reused{}, requests{}, saved{};
    bool ready{};
    template<class Allocate>
    Ref acquire(Size current, Size bytes, Size alignment, Allocate allocate) {
        ++requests;
        const bool hit=ready && tick==current && bytes && bytes<=slot.size &&
                       alignment && slot.offset%alignment==0;
        ready=false;
        if (!hit) {
            slot=allocate();
            tick=current;
        } else {
            ++reused;
            saved+=bytes;
        }
        auto ref=slot;
        ref.size=bytes;
        return ref;
    }
    void finish(Size current, const void* buffer, Size offset) {
        if (current==tick && buffer && slot.buffer==buffer && offset==slot.offset)
            ready=true;
    }
    void invalidate() { ready=false; slot={}; }
};
}
