// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <random>
#include <thread>
#include "video_core/buffer_cache/gow55_epoch.h"
#include "video_core/renderer_vulkan/gow125_copy.h"
#include "video_core/renderer_vulkan/vk_barrier_tracker.h"

namespace vk {
using Pipeline = const int*;
struct CommandBuffer { void endRendering() {} };
}
struct Scheduler {
    std::vector<int> push59, desc59;
    vk::Pipeline gow_index{}, gow_compute{}, gow_bound{};
    bool is_rendering{};
    unsigned vertex_epoch102{}, gow_cs_seen{}, gow_cs_reused{}, gow_cs_after_barrier158{};
    bool gow_buffer_barrier158{};
    void EndRendering();
    template<class F> void Record(F fn) { fn(vk::CommandBuffer{}); }
#include "scheduler.inc"
};
#include "end.inc"
void barrier(Scheduler& scheduler, bool dispatch, bool image) {
    struct { unsigned imageMemoryBarrierCount; } dep_info{unsigned(image)};
#include "dispatch.inc"
}

void hdr(bool precise) {
    Gow158Epoch e;
    assert(e.legacy != precise);
    constexpr u64 addr = 0x1000fff8, period = 1u << 24;
    auto old = e.begin(addr);
    e.touch(addr + period, 16);
    assert((old == e.token(addr)) == precise);
    for (auto offset : {-65528, 0, 7, 8, 15, 65543}) {
        old = e.begin(addr);
        e.touch(addr + offset, 1);
        assert(old != e.token(addr));
    }
    for (auto offset : {-65529, 65544}) {
        old = e.begin(addr);
        e.touch(addr + offset, 1);
        assert(old == e.token(addr));
    }
    for (u64 n : {0u, 32u}) {
        old = e.begin(addr);
        e.touch(UINT64_MAX - 4, n);
        assert(old != e.token(addr));
    }
    if (precise) {
        old = e.begin(addr);
        e.begin(addr + period);
        assert(old != e.begin(addr));
    }
    std::mt19937 rng(45782);
    for (unsigned i = 0; i < 30000; ++i) {
        const u64 base = rng(), lo = base + (rng() % 300000) - 150000;
        const u64 len = 1 + rng() % 200000;
        old = e.begin(base);
        e.touch(lo, len);
        const bool overlap = (lo >> 16) <= ((base+15) >> 16) &&
                             ((lo+len-1) >> 16) >= (base >> 16);
        if (precise || overlap) assert((old != e.token(base)) == overlap);
    }
    old = e.begin(addr);
    std::jthread a([&]{ for (int i=0;i<20000;++i) e.touch(addr + period, 8); });
    std::jthread b([&]{ for (int i=0;i<20000;++i) e.touch(addr + 8, 1); });
    a.join();
    b.join();
    assert(e.token(addr) - old == (precise ? 20000u : 40000u));
}

struct Region { u64 srcOffset, dstOffset, size; };
void ranges(bool split) {
    using namespace Vulkan;
    BarrierTracker tracker;
    std::mt19937 rng(717);
    for (int trial=0; trial<4096; ++trial) {
        std::vector<Region> input;
        u64 a=0, b=0;
        for (unsigned i=0; i<5+unsigned(trial)%14; ++i) {
            a += i==3 ? 32768 : 128;
            b += i==2 ? 65536 : 1024;
            input.push_back({a,b,1+rng()%1024});
        }
        if (trial & 1) std::shuffle(input.begin(),input.end(),rng);
        for (bool dst : {false,true}) {
            tracker.Clear();
            auto start=[&](const Region& r){return dst ? r.dstOffset : r.srcOffset;};
            u64 first=UINT64_MAX,end=0;
            for (auto r:input) {
                first=std::min(first,start(r));
                end=std::max(end,start(r)+r.size);
            }
            auto access=dst ? Access::Write : Access::Read;
            unsigned calls=0;
            bool divided=Gow125::Track158(input,dst,first,end,split,[&](u64 at,u64 len) {
                assert(len && at>=first && at+len<=end);
                ++calls;
                tracker.InsertRange({1,at,at+len-1},access);
            });
            assert(calls == (divided ? 2u : 1u));
            for (auto r:input) {
                for (auto at : {start(r),start(r)+r.size-1})
                    assert(tracker.FindRange({1,at,at},access));
            }
            if (!split || input.size()>16) assert(!divided);
            if (!(trial & 1) && input.size()<=16) {
                assert(divided==split);
                assert(tracker.FindRange({1,16384,16385},access)!=split);
            }
        }
    }
}

void compute(bool reuse) {
    int x=1,y=2;
    for (unsigned flags=0; flags<64; ++flags) {
        Scheduler s;
        bool dispatch=flags&1, image=flags&2, rendering=flags&4;
        assert(s.NeedGowCompute(&x, !(flags&8)));
        s.is_rendering=rendering;
        s.desc59.push_back(1);
        s.push59.push_back(2);
        s.gow_index=&x;
        barrier(s,dispatch,image);
        assert(!s.is_rendering && s.desc59.empty() && s.push59.empty() && !s.gow_index);
        assert(s.vertex_epoch102==unsigned(rendering));
        bool bind=s.NeedGowCompute((flags&16)?&y:&x, !(flags&32));
        assert(bind == !(reuse && flags==1));
        assert(s.gow_cs_after_barrier158 == unsigned(!bind));
    }
}

#include "sample.inc"
void sample() {
    int due=0;
    for (unsigned i=1;i<=5000;++i) due+=Sample158::due(i);
    assert(due==6);
    std::array<u8,Sample158::count*4> bytes{};
    for (u32 i=0;i<Sample158::count;++i) {
        bytes[i*4+3]=255;
        for (int size : {1, 360, 480, 540, 720, 1280, 1920}) {
            assert(Sample158::position(size,i%5,5)<size);
            assert(Sample158::position(size,i/5,3)<size);
        }
    }
    assert(!Sample158(bytes.data()).peak);
    bytes[0]=8; bytes[5]=9; bytes[58]=200;
    Sample158 result(bytes.data());
    assert(result.lit==2 && result.peak==200);
}

int main(int argc,char** argv) {
    sample();
    assert(argc==2);
    unsigned mask=std::atoi(argv[1]);
    assert(bool(mask&2) == !std::getenv("GOW158_NO_RANGES"));
    hdr(mask&1);
    ranges(!std::getenv("GOW158_NO_RANGES"));
    compute(mask&4);
    std::printf("R158 mask=%u passed\n",mask);
    return 0;
}
