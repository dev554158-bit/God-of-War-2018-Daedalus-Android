// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <vector>
#include <array>
#include <cstdint>

namespace Vulkan::Gow161 {
using W = std::uint32_t;
using Code = std::vector<W>;

// In both captured lighting shaders block 107 is a register-file simulation.
// The counter visits each slot in [0,bitCount(mask & 0xfff)) exactly once. There
// are no memory operations, barriers, derivatives or subgroup operations in
// this loop. Preserve the special recurrences, not just the selected slot:
// 15 is the fixed pivot, 16 is overwritten on EVERY iteration,
// and 48 accumulates the new 16 in order. Untaken updates select the old
// integer bits. Never reassociate the floating-point sum.
//
// Only accept the two exact compiled layouts, after the existing schedules.
// Other permutations, patched shaders and different compiler outputs retain
// their original code and do not share these numeric IDs.
inline unsigned lighting(Code& w, std::uint64_t hash) {
    const bool first=hash==0x36a43e99;
    if ((!first && hash!=0xded513de) || w.size()!=(first?21259u:21226u)) return 0;
    std::uint64_t signature=14695981039346656037ull;
    for (W word:w) signature=(signature^word)*1099511628211ull;
    if (first) {
        // Same module with or without the R109 instruction schedule.
        if (signature!=0xa805b0a1e0e4bcd9ull && signature!=0xb2a09bedf9aadaefull) return 0;
    } else if (signature!=0x58dbe20b87808d37ull) return 0;
    const W count=first?1077:1070, base=first?1087:1080;
    const W sub=first?1260:1253, sum=first?1377:1370;
    const W glsl=first?264:288, one=first?238:235;
    const W ui=10, fp=8, boolean=3;
    if (w[0]!=0x07230203 || w[3]<1500 || w[3]>65536) return 0;
    W next=w[3];
    std::array<W,56> regs{};
    std::array<W,12> constants{};
    size_t start=0,end=0;
    // The bitfield length is a constant in the two validated layouts.
    const W mask=first?261:285, width=first?260:284;
    bool width12=false, low12=false, bounded=false;
    for (size_t i=5;i<w.size();) {
        const W* p=w.data()+i;
        const W n=p[0]>>16, op=p[0]&65535u;
        if (!n || n>w.size()-i) return 0;
        if (op==43 && n==4 && p[1]==ui && p[3]<constants.size()) constants[p[3]]=p[2];
        if (op==43 && n==4 && p[1]==ui && p[2]==width) width12=p[3]==12;
        if (op==203 && n==6 && p[1]==ui && p[2]==mask)
            low12=width12 && p[4]==30 && p[5]==width;
        if (op==205 && n==4 && p[1]==ui && p[2]==count) bounded=low12 && p[3]==mask;
        if (op==248 && n==2 && p[1]==105) start=i;
        if (op==248 && n==2 && p[1]==109) { end=i; break; }
        if (start && op==245 && n==7 && p[2]>=base && p[2]<base+56)
            regs[p[2]-base]=p[3];
        i+=n;
    }
    if (!bounded || !start || end<=start || regs[48]!=30 ||
        std::find(regs.begin(),regs.end(),0u)!=regs.end() ||
        std::find(constants.begin(),constants.end(),0u)!=constants.end()) return 0;
    Code body, annotations, out;
    // The generated ID space starts above every definition in the old module.
    const auto emit=[&](W op,W type,std::initializer_list<W> args) {
        W id=next++;
        body.insert(body.end(),{(W(args.size()+3)<<16)|op,type,id});
        body.insert(body.end(),args);
        if (op==131 || op==129) annotations.insert(annotations.end(),{(3u<<16)|71u,id,42u});
        return id;
    };
    body.insert(body.end(),{(2u<<16)|248u,105u});
    const W pivot=emit(124,fp,{regs[15]});
    for (unsigned j=0;j<constants.size();++j) {
        const W active=emit(177,boolean,{constants[j],count});
        const W a=emit(124,fp,{regs[j]});
        const W diff=emit(131,fp,{a,pivot});
        const W weight=emit(12,fp,{glsl,43,diff,31,one});
        const W bits=emit(124,ui,{weight});
        const W accum=emit(124,fp,{regs[48]});
        const W added=emit(129,fp,{accum,weight});
        const W raw=emit(124,ui,{added});
        regs[48]=emit(169,ui,{active,raw,regs[48]});
        regs[j]=emit(169,ui,{active,bits,regs[j]});
        regs[16]=emit(169,ui,{active,bits,regs[16]});
    }
    for (unsigned j=0;j<56;++j)
        body.insert(body.end(),{(4u<<16)|83u,ui,base+j,regs[j]});
    body.insert(body.end(),{(2u<<16)|249u,109u});
    out.assign(w.begin(),w.begin()+5);
    out[3]=next;
    unsigned removed=0, exits=0;
    for (size_t i=5;i<w.size();) {
        if (i==start) {
            out.insert(out.end(),body.begin(),body.end());
            i=end;
        }
        const W* p=w.data()+i;
        const W n=p[0]>>16, op=p[0]&65535u;
        if (!n || n>w.size()-i) return 0;
        if (op==71 && n==3 && p[2]==42 && (p[1]==sub || p[1]==sum)) {
            if (!removed++) out.insert(out.end(),annotations.begin(),annotations.end());
        } else if (op==245 && n==7 && p[4]==106 && p[6]==108) {
            if (p[3]<base || p[3]>=base+56) return 0;
            out.insert(out.end(),{(4u<<16)|83u,ui,p[2],p[3]});
            ++exits;
        } else out.insert(out.end(),p,p+n);
        i+=n;
    }
    if (removed!=2 || exits!=9) return 0;
    w.swap(out);
    return 1;
}

inline void prepare(Code& w, std::uint64_t id) {
    if (id!=0x36a43e99 && id!=0xded513de) return;
    static const bool enabled=!std::getenv("GOW161_NO_LIGHT");
    if (!enabled) return;
    const bool changed=lighting(w,id)!=0;
    static std::atomic<unsigned> reports[2]{};
    if (reports[id==0x36a43e99].fetch_add(1,std::memory_order_relaxed)<4)
        std::fprintf(stderr,"GOW161 shader=%08x lighting12=%d words=%zu\n",
                     unsigned(id),int(changed),w.size());
}
} // namespace Vulkan::Gow161
