// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace Gow217 {
// Only the dynamic vertex layout survives across draws. Always fetch the
// current buffer descriptors, even when only the address or length changed.
template<unsigned Max>
struct Layout {
    std::array<uint64_t, Max> keys{};
    unsigned count{};
    // True only after EmitVertexBuffers has matched or recorded this layout.
    // A resolve abandoned before emission must not mark Vulkan state current.
    bool emitted{};
    static bool instanced(uint64_t key) { return (key & (uint64_t{1}<<29))!=0; }
    static uint32_t divisor(uint64_t key) { return static_cast<uint32_t>(key>>32); }

    void invalidate() { count=0; emitted=false; }

    template<class Inputs, class Stage, class Buffers, class Build>
    bool resolve(const Inputs& inputs, const Stage& stage, Buffers& buffers,
                 uint32_t rate0, uint32_t rate1, Build build) {
        bool changed = count!=inputs.size();
        unsigned i=0;
        for (const auto& attr : inputs) {
            const auto b=attr.GetSharp(stage);
            buffers.emplace_back(b);
            const auto step=attr.GetStepRate();
            using Step=decltype(attr.GetStepRate());
            const uint32_t divisor=step==Step::OverStepRate0 ? rate0 :
                                   step==Step::OverStepRate1 ? rate1 : 1;
            // Exact GCN fields: stride 14, data format 4, number format 3,
            // semantic 8, input rate 1, divisor 32. No hash collisions.
            const uint64_t key=uint64_t(b.stride) | (uint64_t(b.data_format)<<14) |
                (uint64_t(b.num_format)<<18) | (uint64_t(attr.semantic)<<21) |
                (uint64_t(step!=Step::None)<<29) | (uint64_t(divisor)<<32);
            changed |= keys[i]!=key;
            keys[i++]=key;
        }
        if (changed) {
            invalidate();
            build(keys);
            count=i;
        }
        return !changed;
    }
};

// The permutation contains only nonempty streams. Keep a direct mapping to the merged interval for each.
template<unsigned Max>
struct StreamMap {
    static_assert(Max<=255);
    std::array<uint8_t,Max> index{};
    std::array<uint8_t,Max> order{};
    unsigned count{};

    template<class Buffers, class Ranges>
    void merge(const Buffers& buffers, Ranges& out) {
        if (buffers.size()==1) {
            const auto& b=buffers[0];
            const uint64_t start=b.base_address;
            if (start && b.GetSize()) out.emplace_back(start,start+b.GetSize());
            index[0]=0;
            return;
        }
        // Reuse only the *order*, never previous frame addresses or sizes.
        // Restart with the general merge if a slot is absent or out of order.
        if (count==buffers.size()) {
            unsigned i=0;
            for (;i<count;++i) {
                const auto slot=order[i];
                const auto& b=buffers[slot];
                const uint64_t base=b.base_address, size=b.GetSize();
                if (!base || !size || (i && base<out.back().base_address)) break;
                const auto end=base+size;
                if (!i || out.back().end_address<base) out.emplace_back(base,end);
                else out.back().end_address=std::max(out.back().end_address,end);
                index[slot]=static_cast<uint8_t>(out.size()-1);
            }
            if (i==count) return;
            out.clear();
        }
        struct Interval { uint64_t base,end; };
        std::array<Interval,Max> intervals;
        unsigned n=0;
        for (const auto& b : buffers) {
            const uint64_t base=b.base_address, size=b.GetSize();
            if (!base || !size) continue;
            intervals[n++]={base,base+size};
        }
        // The previous permutation is only a starting point. Recheck every
        // address so changes in geometry cannot select an old range.
        if (count!=n) {
            count=n;
            for (unsigned i=0;i<n;++i) order[i]=static_cast<uint8_t>(i);
        }
        for (unsigned i=1;i<n;++i) {
            const auto slot=order[i];
            unsigned j=i;
            while (j && intervals[slot].base<intervals[order[j-1]].base) {
                order[j]=order[j-1];
                --j;
            }
            order[j]=slot;
        }
        for (unsigned i=0;i<n;++i) {
            const auto& r=intervals[order[i]];
            if (!i || out.back().end_address<r.base) out.emplace_back(r.base,r.end);
            else out.back().end_address=std::max(out.back().end_address,r.end);
            index[order[i]]=static_cast<uint8_t>(out.size()-1);
        }
    }
};
}
