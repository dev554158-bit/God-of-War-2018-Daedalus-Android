// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace Gow210 {
// Reassemble a new material from previously resolved, read-only views.
// Never modify image state during the probe. The caller rechecks freshness,
// backing, redirects, targets and barriers before publishing any binding.
template<class Bank,class Images,class Resources,class HashWord,class Emit>
bool Gather(Bank& bank,Images images,const Resources& res,const HashWord* hashes,
            uint64_t generation,Emit emit) {
    for (unsigned i=0;i<res.size();++i) {
        const auto& r=res[i];
        const auto flags=uint32_t(r.is_depth)<<1 | uint32_t(r.is_array)<<2 |
                         uint32_t(r.needs_native)<<3;
        if (r.is_written || r.table.count || unsigned(r.mip_fallback_mode)) return false;
        auto* pair=&bank[2*(hashes[i]%(bank.size()/2))];
        static_assert(sizeof(pair->sharp)==sizeof(images[i]));
        const auto match=[&](const auto& e) {
            return e.flags==flags && e.found_generation==generation &&
                   !std::memcmp(e.sharp.data(),&images[i],sizeof(images[i]));
        };
        const auto* e=match(pair[0])?pair:match(pair[1])?pair+1:nullptr;
        if (!e || !e->found_id || !e->view_memo.view_id ||
            e->view_memo.image_id!=e->found_id || !emit(i,*e)) return false;
    }
    return true;
}
}

namespace Gow210 {
// A stream of new textures should not pay for two failed probes per draw.
// Retry after a bounded interval when a batch produced almost no useful hits.
struct ProbeBudget {
    unsigned tries{},hits{},skip{};
    bool allow() {
        if (skip) { --skip; return false; }
        return true;
    }
    void finish(bool used) {
        hits+=used;
        if (++tries==32) {
            if (hits<4) skip=224;
            tries=hits=0;
        }
    }
};
}
