// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow159_boot.h"
#include <array>
#include <cassert>
#include <thread>
using namespace Gow159;

static void simulate(bool signal, bool scene, bool visible, bool single, bool compatible,
                     bool late, bool shouldRecover) {
    Boot state;
    display(112,0);
    unsigned restored=0;
    std::array<std::uint32_t,2*Pair::count> words{};
    for (unsigned n=1;n<=900;++n) {
        if (n==256) display(n,signal ? 0 : 100);
        bool recovery=state.next(compatible);
        if (recovery) {
            assert(shouldRecover && n>=256 && n<832);
            ++restored;
        }
        if (compatible && state.request(recovery && state.remaining==1)) {
            for (unsigned j=0;j<Pair::count;++j) {
                words[j]=(511u<<10)|(511u<<20)|(scene ? 432u : 0u);
                words[j+Pair::count]=(3u<<30)|
                    (visible || recovery || (single && n!=256) ? (600u<<10) : 0u);
            }
            const Pair p(words.data());
            assert(p.scene==(scene ? Pair::count : 0u));
            assert(p.peak==(visible || recovery || (single && n!=256) ? 600u : 0u));
            if (!late) state.complete(n,p.lost());
        }
        if (late && n==state.issued+16) state.complete(state.issued,true);
    }
    assert(restored==(shouldRecover ? 2u : 0u));
}

int main() {
    for (int flags=0;flags<8;++flags) {
        assert(eligible("SM-S938B",flags&1,flags&2,flags&4)==!flags);
        assert(!eligible(nullptr,flags&1,flags&2,flags&4));
        assert(!eligible("NX789J",flags&1,flags&2,flags&4));
        assert(!eligible("Turnip Adreno (TM) 830",flags&1,flags&2,flags&4));
        assert(!eligible("Turnip Adreno (TM) 840",flags&1,flags&2,flags&4));
    }
    for (int flags=0;flags<64;++flags) {
        simulate(flags&1,flags&2,flags&4,flags&8,flags&16,flags&32,flags==19);
    }
    display(256,30);
    Boot healthy;
    unsigned copies=0;
    for (unsigned i=0;i<900;++i) {
        assert(!healthy.next(true));
        if (healthy.request()) {
            healthy.complete(healthy.issued,false);
            ++copies;
        }
    }
    assert(copies==1);
    display(256,0);
    Boot b;
    for (int i=0;i<160;++i) b.next(true);
    assert(b.request());
    b.next(false);
    while (b.serial<192) b.next(true);
    assert(b.request());
    std::jthread stale([&]{b.complete(160,true);});
    stale.join();
    assert((b.result.load() & 3)==Boot::Pending);
    b.complete(192,false);
    assert(!b.next(true) && b.failures==0);
    std::array<std::uint32_t,2*Pair::count> words{};
    for (unsigned j=0;j<8;++j) {
        assert(!Pair(words.data()).lost());
        words[j]=192;
    }
    assert(Pair(words.data()).lost());
    for (unsigned shift : {0,10,20}) {
        words.back()=1u<<shift;
        assert(!Pair(words.data()).lost());
    }
}
