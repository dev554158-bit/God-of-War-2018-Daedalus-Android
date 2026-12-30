// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace Vulkan::Gow163 {
using W = std::uint32_t;
using Code = std::vector<W>;
inline bool candidate(std::uint64_t id) {
    return id==0x02cd57bb || id==0xf9f6e0ee;
}

// Exact layouts after the earlier varying and instruction schedules.
// Two read-only joint palettes. Each row starts at joint * 12 + {0,4,8}
// in uint words. All four components are read once in the same basic block.
// Keep the SSBO bindings, offsets, 48-byte joint stride and every FP operation.
inline unsigned palettes(Code& w, std::uint64_t id) {
    if (!candidate(id) || w.size()<5 || w[0]!=0x07230203 || w[3]>65536) return 0;
    std::uint64_t hash=14695981039346656037ull;
    for (W v:w) hash=(hash^v)*1099511628211ull;
    switch (hash) {
    case 0x137bde925d491559ull: case 0x17b85980096616fdull: case 0x1c4745c7d9dd9b9bull:
    case 0x247be46a2949e18ull: case 0x3cf0fdad7306e0f4ull: case 0x4efcde413d389ddfull:
    case 0x5444b3d726860467ull: case 0x557783f84a17fe13ull: case 0x56d51eacbbcf0e76ull:
    case 0x5b7095ad36cb0b8aull: case 0x6e141166d27b244aull: case 0x843c9421561f1d55ull:
    case 0x996aeef857383d92ull: case 0xa2841d3c592ebba0ull: case 0xa8af404171ecf2e6ull:
    case 0xa8bf518d80c3a724ull: case 0xaa65f11da6f64a57ull: case 0xaf65cd3a50bb2d8bull:
    case 0xb56b5d281350f465ull: case 0xc052079d06ea3262ull: case 0xdea9e0550fadfee6ull:
    case 0xe4ba97dc0892578eull: case 0xecf2d5aed28b477full: case 0xf997cf150e26469dull:
        if (id!=0x2cd57bb) return 0;
        break;
    case 0x3597bc0ea69434d8ull: case 0x545865710b7c6e29ull: case 0xc082f13dcfbf86a2ull:
        if (id!=0xf9f6e0ee) return 0;
        break;
    default: return 0;
    }
    const bool skin=id==0x02cd57bb;
    const W first=skin?101:112;
    const W two=skin?117:128;
    const W base=w[3], array=base, block=base+1, storage=base+2, pointer=base+3;
    W next=base+4;
    struct Component { W vector=0, lane=0; };
    std::vector<Component> pending(base);
    struct Row { W index=0, value=0, count=0; };
    Row rows[2]{};
    W replaced=0, declarations=0, reads=0;
    bool annotated=false;
    Code out(w.begin(),w.begin()+5);
    out.reserve(w.size());
    for (size_t i=5;i<w.size();) {
        const W* p=w.data()+i;
        const W n=p[0]>>16, op=p[0]&65535;
        if (!n || n>w.size()-i) return 0;
        if (op==71 && !annotated) {
            out.insert(out.end(),{(4u<<16)|71u,array,6u,16u, // ArrayStride
                                  (3u<<16)|71u,block,2u,    // Block
                                  (5u<<16)|72u,block,0u,35u,0u});
            annotated=true;
        }
        if (op==59 && n==4 && p[2]>=first && p[2]<=first+1 && p[3]==12) {
            if (!declarations++) {
                out.insert(out.end(),{(3u<<16)|29u,array,22u, // runtime array of uvec4
                                      (3u<<16)|30u,block,array,
                                      (4u<<16)|32u,storage,12u,block,
                                      (4u<<16)|32u,pointer,12u,22u});
            }
            out.insert(out.end(),{p[0],storage,p[2],12u});
        } else if (op==65 && n==6 && p[3]>=first && p[3]<=first+1) {
            auto& row=rows[p[3]-first];
            const W lane=row.count++%4;
            if (lane==0) {
                row.index=next++;
                const W addr=next++;
                row.value=next++;
                out.insert(out.end(),{(5u<<16)|194u,10u,row.index,p[5],two,
                                      (6u<<16)|65u,pointer,addr,p[3],p[4],row.index,
                                      (4u<<16)|61u,22u,row.value,addr});
                ++reads;
            }
            pending[p[2]]={row.value,lane};
        } else if (op==61 && n==4 && pending[p[3]].vector) {
            auto& src=pending[p[3]];
            out.insert(out.end(),{(5u<<16)|81u,p[1],p[2],src.vector,src.lane});
            src.vector=0;
            ++replaced;
        } else out.insert(out.end(),p,p+n);
        i+=n;
    }
    if (!annotated || declarations!=2 || reads!=24 || replaced!=96 ||
        rows[0].count!=48 || rows[1].count!=48) return 0;
    out[3]=next;
    w.swap(out);
    return reads;
}

inline void prepare(Code& w, std::uint64_t id) {
    static const bool active=!std::getenv("GOW163_NO_PALETTES");
    if (!active || !candidate(id)) return;
    const auto reads=palettes(w,id);
    static std::atomic<unsigned> reports{};
    if (reports.fetch_add(1,std::memory_order_relaxed)<32)
        std::fprintf(stderr,"GOW163 shader=%08x paletteRows=%u words=%zu\n",
                     unsigned(id),reads,w.size());
}
} // namespace Vulkan::Gow163
