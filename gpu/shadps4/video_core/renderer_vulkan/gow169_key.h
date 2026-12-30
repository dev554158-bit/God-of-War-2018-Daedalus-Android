// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <functional>
namespace Gow169 {
// Cold lookup hints, never a cache of Vulkan handles. Only recover the
// original ignored fields. A full key lookup remains mandatory on collisions.
template<class Key>
class Hints {
    struct Fields {
        std::uint32_t mask{};
        struct Alpha { unsigned src:5, dst:5, op:3; };
        std::array<Alpha,8> alpha{};
    };
    std::array<Fields,512> hints{};
public:
    template<class Map>
    auto Find(Map& pipelines, const Key& raw, bool remember, unsigned& aliases) {
        auto exact=pipelines.find(raw);
        if (exact!=pipelines.end() || raw.num_color_attachments>8) return exact;
        auto key=raw;
        Fields original{};
        original.mask=key.cb_shader_mask.raw;
        key.cb_shader_mask.raw=0;
        for (unsigned i=0;i<key.num_color_attachments;++i) {
            auto& b=key.blend_controls[i];
            // In vk_graphics_pipeline only A can affect SrcAlpha rewriting.
            // Keep it for every enabled blend, including square passes.
            if (b.enable) key.cb_shader_mask.raw|=original.mask & (8u<<(4*i));
            if (b.separate_alpha_blend) continue;
            original.alpha[i]={unsigned(b.alpha_src_factor),unsigned(b.alpha_dst_factor),
                               unsigned(b.alpha_func)};
            b.alpha_src_factor={};
            b.alpha_dst_factor={};
            b.alpha_func={};
        }
        auto& slot=hints[std::hash<Key>{}(key)%hints.size()];
        const auto keep=key.cb_shader_mask.raw;
        key.cb_shader_mask.raw=slot.mask;
        for (unsigned i=0;i<key.num_color_attachments;++i) {
            auto& b=key.blend_controls[i];
            if (b.enable && ((keep^slot.mask)&(8u<<(4*i)))) {
                if (remember) slot=original;
                return exact;
            }
            if (b.separate_alpha_blend) continue;
            b.alpha_src_factor=static_cast<decltype(b.alpha_src_factor)>(slot.alpha[i].src);
            b.alpha_dst_factor=static_cast<decltype(b.alpha_dst_factor)>(slot.alpha[i].dst);
            b.alpha_func=static_cast<decltype(b.alpha_func)>(slot.alpha[i].op);
        }
        auto it=pipelines.find(key);
        if (it!=pipelines.end()) ++aliases;
        else if (remember) slot=original;
        return it;
    }
};
}
