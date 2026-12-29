// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace VideoCore::Tlou2 {
// Called only when a replacement has received the original image contents.
// Move ownership before FreeImage releases metadata by UID. Never rebuild the
// live slice mask from the image's initial clear mask.
template <typename Image, typename MetaMap>
bool TransferHtile(const Image& src, Image& dst, MetaMap& metas) {
    const auto address = src.info.meta_info.htile_addr;
    auto& target = dst.info.meta_info;
    if (!address || src.info.guest_address != dst.info.guest_address ||
        (target.htile_addr && target.htile_addr != address)) {
        return false;
    }
    auto it = metas.find(address);
    if (it == metas.end()) return false;
    auto& meta = it.value();
    if (meta.type != decltype(meta.type)::HTile || meta.owner_uid != src.image_uid) {
        return false;
    }
    meta.owner_uid = dst.image_uid;
    target.htile_addr = address;
    target.htile_clear_mask = meta.clear_mask;
    return true;
}
} // namespace VideoCore::Tlou2
