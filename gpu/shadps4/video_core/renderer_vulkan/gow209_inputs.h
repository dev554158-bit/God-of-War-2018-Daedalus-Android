// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace Gow209 {
// Only the copied fragment descriptors enter the FIFO. The recorder keeps
// ownership of all image, view, registry, layout and barrier decisions.
template<class Image, class Stage, class Valid, class Hash>
bool Prepare(uint8_t* dst,const Stage& stage,Valid valid,Hash hash) {
    static_assert(std::is_trivially_copyable_v<Image> && sizeof(Image)%8==0 &&
                  alignof(Image)<=8);
    auto* hashes=dst+stage.images.size()*sizeof(Image);
    for (const auto& res:stage.images) {
        if (res.is_written || res.table.count || unsigned(res.mip_fallback_mode)) return false;
        const auto image=res.GetSharp(stage);
        if (!image || !valid(image)) return false;
        const uint64_t h=hash(image,res);
        std::memcpy(dst,&image,sizeof(Image));
        std::memcpy(hashes,&h,sizeof(h));
        dst+=sizeof(Image);
        hashes+=sizeof(h);
    }
    return true;
}
}
