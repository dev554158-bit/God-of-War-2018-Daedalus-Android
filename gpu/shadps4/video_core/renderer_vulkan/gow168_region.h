// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "video_core/gow200_policy.h"

#include <cstddef>
#include <span>
#include "video_core/amdgpu/pm4_opcodes.h"

namespace Gow168 {
using Op = AmdGpu::PM4ItOpcode;
constexpr bool Direct(Op op) {
    return op==Op::DrawIndexAuto || op==Op::DrawIndex2 || op==Op::DrawIndexOffset2;
}

// Match the register banks replayed by Liverpool. No indirect pointers,
// conditional execution, markers with payloads, writes, copies, CE or waits.
constexpr bool Safe(Op op, unsigned n, u32 arg) {
    switch (op) {
    case Op::Nop: return n==1;
    case Op::IndexType:
    case Op::IndexBufferSize:
    case Op::NumInstances: return n==1;
    case Op::IndexBase: return n==2;
    case Op::DrawIndexAuto: return n==2;
    case Op::DrawIndex2: return n==5;
    case Op::DrawIndexOffset2: return n==4;
    case Op::SetConfigReg:
    case Op::SetContextReg:
    case Op::SetShReg:
    case Op::SetUconfigReg: {
        if (n<2 || arg>=65536) return false;
        const unsigned limit=op==Op::SetConfigReg ? 0xc00 : op==Op::SetContextReg ? 0x2000 :
                             op==Op::SetShReg ? 0x200 : 0x1000;
        return arg<limit && n-1<=limit-arg;
    }
    default: return false;
    }
}
struct Window {
    unsigned cold200{};
    unsigned epoch{}, remaining{}, budget{}, throttle{};
    bool Open(unsigned signal) {
        if (signal==epoch) return false;
        epoch=signal;
        remaining=90;
        budget=96;
        throttle=0;
        return true;
    }
    void EndFrame() { if (remaining) --remaining; if (cold200) --cold200; }
    void Miss() {
        cold200=2;
        // A new batch of misses is also a signal for mapped or packed assets.
        remaining=remaining<4 ? 4 : remaining;
        if (budget<16) budget=16;
        throttle=0;
    }
    bool Try() {
        if (!remaining || !budget) return false;
        if (throttle) { --throttle; return false; }
        --budget;
        return true;
    }
    void Cool(bool useful) { throttle=useful ? 0 : 15; }
};

struct Run {
    unsigned draws{};
    std::size_t words{};
};
template<class Apply>
Run Scan(std::span<const u32> words, unsigned limit, Apply&& apply) {
    Run out;
    while (out.words<words.size() && out.draws<limit && out.words<4096) {
        const auto packet=words.subspan(out.words);
        const auto head=packet[0];
        if ((head>>30)==2) { ++out.words; continue; }
        if ((head>>30)!=3 || (head&3)!=0) break;
        const unsigned n=1+((head>>16)&0x3fff);
        const auto op=static_cast<Op>((head>>8)&255);
        if (n>=packet.size() || n>4095-out.words || !Safe(op,n,packet[1])) break;
        if (!apply(packet.first(n+1),op)) break;
        out.words+=n+1;
        out.draws+=unsigned(Direct(op));
    }
    return out;
}
}
