// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "shader_recompiler/frontend/decode.h"
#include <cstring>
#include <span>
#include <vector>

namespace Shader::Wad137 {
// Call only after comparing the complete source program. A miss is decoded
// from that source, never from a pointer or an opcode supplied by the index.
inline bool Mixed188(std::span<const u32> code, std::span<const u32> ids,
                     const unsigned char* dict, u32 limit, std::vector<Gcn::GcnInst>& out) {
    if (ids.empty() || ids.size()>code.size()) return false;
    const bool packed=ids[0]==0xfffffffdu;
    if (packed && (ids.size()<3 || !ids[1] || ids[1]>code.size() ||
                   ids.size()!=2+(size_t(ids[1])*3+3)/4)) return false;
    const size_t count=packed?ids[1]:ids.size();
    size_t pos=0;
    Gcn::GcnDecodeContext decoder{};
    out.clear();
    out.reserve(count);
    const auto fail=[&] { out.clear(); return false; };
    const auto token=[&](size_t i) {
        u32 id{};
        if (packed) {
            std::memcpy(&id,reinterpret_cast<const unsigned char*>(ids.data()+2)+3*i,3);
            if (id==0xffffffu) id=0xfffffffeu;
        } else {
            id=ids[i];
        }
        return id;
    };
    for (size_t i=0;i<count;++i) {
        if (pos>=code.size()) return fail();
        if (i+24<count) {
            auto future=token(i+24);
            if (future<limit) {
                const auto* p=dict+sizeof(Gcn::GcnInst)*future;
                __builtin_prefetch(p);
                __builtin_prefetch(p+64);
                __builtin_prefetch(p+128);
                __builtin_prefetch(p+192);
                __builtin_prefetch(p+256);
                __builtin_prefetch(p+320);
            }
        }
        const auto id=token(i);
        if (id<limit) {
            auto& inst=out.emplace_back();
            std::memcpy(&inst,dict+sizeof(inst)*id,sizeof(inst));
        } else if (id==0xfffffffeu) {
            alignas(8) u32 words[8]{};
            const auto left=code.size()-pos;
            std::memcpy(words,code.data()+pos,sizeof(u32)*(left<4?left:4));
            Gcn::GcnCodeSlice slice(words,words+8);
            auto& inst=out.emplace_back(decoder.decodeInstruction(slice));
            if (inst.length!=(slice.position()-words)*sizeof(u32)) return fail();
        } else {
            return fail();
        }
        const auto& inst=out.back();
        if (!inst.length || inst.length%4 || inst.length>16 ||
            inst.src_count>Gcn::GcnMaxSrcCount || inst.dst_count>Gcn::GcnMaxDstCount) return fail();
        pos+=inst.length/4;
    }
    if (pos!=code.size()) return fail();
    return true;
}
} // namespace Shader::Wad137
