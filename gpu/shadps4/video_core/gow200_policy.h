// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
namespace Gow200 {
// The real fault page is always included. Speculative dirtying can be
// restricted after repeated hits to the same 64 KiB band. R154 immediately
// widens on a different band and backs off for sixteen faults.
constexpr bool Local(unsigned history,unsigned band,unsigned previous,unsigned protectedPages) {
    return (history & 31)==band && (history & 32) && previous<=4 &&
           protectedPages>1 && protectedPages<=64;
}
// A ready leader may hide a second pipeline behind it. Probe at most one
// extra safe draw during a recent miss while other required work is queued.
constexpr bool Probe(bool deferred,bool cold,unsigned ordinal,bool busy,long long us) {
    return deferred && cold && ordinal==1 && busy && us<250;
}

// Batch small live deltas for up to two extra ticks. An attempted write
// resets the delay, never the generation. Offline and final saves bypass it.
struct Checkpoints {
    unsigned delayed{};
    bool Due(bool live,unsigned long long saved,unsigned long long requested) {
        if (live && saved && requested>saved && requested-saved<32 && delayed<2) {
            ++delayed;
            return false;
        }
        delayed=0;
        return true;
    }
};
}
