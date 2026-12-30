// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace Vulkan::Gow162 {
using W = std::uint32_t;
using Code = std::vector<W>;

struct Profile {
    W id, words;
    std::uint64_t scheduled, plain;
    W mask, first, middle, last;
};

// Exact post-schedule layouts. The 56-slot shaders already went through
// R161 so their middle loop is gone. The 64-slot variants still have it.
inline constexpr Profile profiles[]{
    {0x36a43e99,20503,0xfabad3b35f093316ull,0xb18ee500562e8934ull,261,684,0,1396},
    {0xded513de,20470,0xc2f82162efc1e5adull,0xc2f82162efc1e5adull,285,677,0,1389},
    {0x1ea6b721,23637,0xbeb0754cd83a411eull,0xbeb0754cd83a411eull,296,851,1291,1641},
    {0x5d567655,23685,0xae326d37256983c1ull,0xae326d37256983c1ull,290,857,1298,1648},
    {0xf3db11ce,23637,0x7c9d063ad2f7e346ull,0x7c9d063ad2f7e346ull,296,850,1291,1641},
};

inline const Profile* profile(std::uint64_t id) {
    for (const auto& row:profiles)
        if (row.id==id) return &row;
    return nullptr;
}

// First and last loops start with the same low twelve bits. Each exits
// on FindILsb == -1, clears exactly that bit and increments its zero-based
// index once per iteration. The middle loop uses bitCount(mask) directly.
// Therefore no body visits an index >=12. Preserve the actual false arm
// of each select, which may be a computed value rather than a loop phi.
// Never change the bit search, loads, FP operations, or loop exit tests.
inline unsigned prune(Code& w, std::uint64_t id, unsigned stages=7) {
    const auto* row=profile(id);
    if (!row || w.size()!=row->words || w[0]!=0x07230203 || w[3]>65536) return 0;
    std::uint64_t sig=14695981039346656037ull;
    for (W v:w) sig=(sig^v)*1099511628211ull;
    if (sig!=row->scheduled && sig!=row->plain) return 0;
    const W slots=row->middle?64:56;
    const W expected=((stages&1)?slots-13:0) +
                     ((stages&2) && row->middle?2*(slots-12):0) +
                     ((stages&4)?slots-12:0);
    if (!expected) return 0;
    std::vector<W> constants(w[3],~0u);
    std::vector<bool> unused(w[3]);
    W skipped=0, copies=0;
    bool bounded=false;
    Code out(w.begin(),w.begin()+5);
    out.reserve(w.size());
    for (size_t i=5;i<w.size();) {
        const W* p=w.data()+i;
        const W n=p[0]>>16, op=p[0]&65535u;
        if (!n || n>w.size()-i) return 0;
        if (op==43 && n==4 && p[1]==10) constants[p[2]]=p[3];
        if (op==203 && n==6 && p[1]==10 && p[2]==row->mask)
            bounded=constants[p[4]]==0 && constants[p[5]]==12;
        if (bounded && op==170 && n==5 && constants[p[4]]>=12 && constants[p[4]]<slots &&
            (((stages&1) && p[3]==row->first) || ((stages&2) && p[3]==row->middle) ||
             ((stages&4) && p[3]==row->last))) {
            unused[p[2]]=true;
            ++skipped;
        } else if (op==169 && n==6 && unused[p[3]]) {
            out.insert(out.end(),{(4u<<16)|83u,p[1],p[2],p[5]});
            ++copies;
        } else out.insert(out.end(),p,p+n);
        i+=n;
    }
    if (skipped!=expected || copies!=expected) return 0;
    w.swap(out);
    return copies;
}

// Each loop only reads SSA registers. BroadcastFirst partitions lanes by
// equal index. A lane with the initial flag set eventually reads its own
// index, then exits immediately. Until then its carried value never changes.
// Inactive lanes keep the initial value. Out-of-range reads use slot zero.
// Keep both block labels at the boundaries so incoming and outgoing edges
// (including successor phis) are unchanged.
struct Lookup {
    W id, words;
    std::uint64_t scheduled, plain;
    W header, slots;
};
inline constexpr Lookup lookups[]{
    {0x24ea4a07,16893,0x7a9f10206c6038bfull,0x7a9f10206c6038bfull,103,76},
    {0x5aaf6262,21530,0x74966feb0ec7ac26ull,0xce6b930edf0236e6ull,115,96},
    {0x0bbbebd2,23075,0x700bb2fc079879bfull,0x700bb2fc079879bfull,119,96},
    {0xafdbc1fc,18921,0x14d076a69469307cull,0x14d076a69469307cull,118,80},
};
inline const Lookup* lookup(std::uint64_t id) {
    for (const auto& row:lookups)
        if (row.id==id) return &row;
    return nullptr;
}

inline unsigned lower(Code& w, std::uint64_t id) {
    const auto* row=lookup(id);
    if (!row || w.size()!=row->words || w[0]!=0x07230203 || w[3]>65536) return 0;
    std::uint64_t sig=14695981039346656037ull;
    for (W v:w) sig=(sig^v)*1099511628211ull;
    if (sig!=row->scheduled && sig!=row->plain) return 0;
    W next=w[3], replaced=0;
    W constants[96]{};
    Code out(w.begin(),w.begin()+5);
    out.reserve(w.size());
    for (size_t i=5;i<w.size();) {
        const W* p=w.data()+i;
        const W n=p[0]>>16, op=p[0]&65535u;
        if (!n || n>w.size()-i) return 0;
        if (op==43 && n==4 && p[1]==10 && p[3]<96) constants[p[3]]=p[2];
        out.insert(out.end(),p,p+n);
        i+=n;
        if (op!=248 || n!=2 || replaced==2 || p[1]!=row->header+6*replaced) continue;
        const W label=p[1];
        const auto take=[&](W opcode, W length) -> const W* {
            if (length>w.size()-i || w[i]!=((length<<16)|opcode)) return nullptr;
            i+=length;
            return w.data()+i-length;
        };
        const auto flag=take(245,7), carry=take(245,7), active=take(245,7);
        const auto loop=take(246,4);
        if (!flag || !carry || !active || !loop || active[3]!=flag[3] ||
            loop[1]!=label+5 || !take(249,2) || !take(248,2)) return 0;
        const auto group=take(338,5), same=take(170,5), both=take(167,5);
        if (!group || !same || !both || same[3]!=group[2] || same[4]!=group[4] ||
            both[3]!=flag[2] || both[4]!=same[2] || !take(247,3) ||
            !take(250,4) || !take(248,2)) return 0;
        const W index=group[4];
        W values[96]{}, previous=0;
        for (W j=0;j<row->slots;++j) {
            const auto eq=take(170,5), sel=take(169,6);
            if (!eq || !sel || eq[3]!=group[2] || eq[4]!=constants[j] ||
                sel[3]!=eq[2] || sel[5]!=(j?previous:sel[4])) return 0;
            values[j]=sel[4]==carry[2]?carry[3]:sel[4];
            previous=sel[2];
        }
        if (!take(249,2) || !take(248,2)) return 0;
        const auto result=take(245,7), invert=take(168,4), again=take(167,5);
        if (!result || !invert || !again || result[3]!=previous ||
            result[5]!=carry[2] || result[2]!=carry[5] || invert[3]!=both[2] ||
            again[3]!=active[2] || again[4]!=invert[2] ||
            !take(249,2) || !take(248,2) || !take(250,4)) return 0;

        // Seven levels, shared bit predicates. Odd tails only matter for
        // invalid indices, masked out below with an unsigned range check.
        const W fallback=values[0];
        for (W size=row->slots, bit=1;size>1;size=(size+1)/2,bit*=2) {
            const W masked=next++, high=next++;
            out.insert(out.end(),{(5u<<16)|199u,10u,masked,index,constants[bit],
                                  (5u<<16)|171u,3u,high,masked,constants[0]});
            for (W j=0;j<size/2;++j) {
                const W pick=next++;
                out.insert(out.end(),{(6u<<16)|169u,10u,pick,high,values[2*j+1],values[2*j]});
                values[j]=pick;
            }
            if (size&1) values[size/2]=values[size-1];
        }
        const W valid=next++, selected=next++;
        out.insert(out.end(),{(5u<<16)|178u,3u,valid,index,constants[row->slots-1],
                              (6u<<16)|169u,10u,selected,valid,values[0],fallback,
                              (6u<<16)|169u,10u,result[2],flag[3],selected,carry[3],
                              (2u<<16)|249u,label+5});
        ++replaced;
    }
    if (replaced!=2) return 0;
    out[3]=next;
    w.swap(out);
    return replaced;
}

inline void prepare(Code& w, std::uint64_t id) {
    static const bool enabled=!std::getenv("GOW162_NO_MASK");
    static const bool direct=!std::getenv("GOW162_NO_LOOKUP");
    const unsigned slots=enabled?prune(w,id):0;
    const unsigned reads=direct?lower(w,id):0;
    static std::atomic<unsigned> reports{};
    if ((slots || reads) && reports.fetch_add(1,std::memory_order_relaxed)<32)
        std::fprintf(stderr,"GOW162 shader=%08x maskSlots=%u lookups=%u words=%zu\n",
                     unsigned(id),slots,reads,w.size());
}
} // namespace Vulkan::Gow162
