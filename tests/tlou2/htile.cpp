// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstdint>
#include <tsl/robin_map.h>
#include "video_core/texture_cache/tlou2_htile.h"

struct Image {
    uint64_t image_uid;
    struct {
        uint64_t guest_address;
        struct {
            uint64_t htile_addr;
            int32_t htile_clear_mask = -1;
        } meta_info;
    } info;
};
struct Meta {
    enum Kind { HTile, CMask } type;
    uint64_t owner_uid;
    int32_t clear_mask;
};

int main() {
    using VideoCore::Tlou2::TransferHtile;
    tsl::robin_map<uint64_t, Meta> metas;
    Image src{11, {100, {20}}}, dst{12, {100, {0}}};
    assert(!TransferHtile(src, dst, metas));
    auto& record = metas[20];
    record = {Meta::CMask, 11, 5};
    assert(!TransferHtile(src, dst, metas));
    record = {Meta::HTile, 13, 5};
    assert(!TransferHtile(src, dst, metas));
    assert(record.owner_uid == 13 && !dst.info.meta_info.htile_addr);
    record.owner_uid = 11;
    dst.info.guest_address = 101;
    assert(!TransferHtile(src, dst, metas));
    dst.info.guest_address = 100;
    dst.info.meta_info.htile_addr = 21;
    assert(!TransferHtile(src, dst, metas));
    assert(dst.info.meta_info.htile_addr == 21 && record.owner_uid == 11);
    for (uint64_t address : {0, 20}) {
        for (int32_t mask : {0, 5, -1, INT32_MIN}) {
            record = {Meta::HTile, 11, mask};
            dst.info.meta_info = {address};
            assert(TransferHtile(src, dst, metas));
            assert(record.owner_uid == 12 && record.clear_mask == mask);
            assert(dst.info.meta_info.htile_addr == 20 && dst.info.meta_info.htile_clear_mask == mask);
            assert(!TransferHtile(src, dst, metas));
        }
    }
}
