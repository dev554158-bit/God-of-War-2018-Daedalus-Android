// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <span>

namespace Shader::Tlou2 {
inline bool Enabled() {
    static const bool active = [] {
        const char* value = std::getenv("DAEDALUS_TLOU2_GPU");
        return value && value[0] == '1' && !value[1];
    }();
    return active;
}

// Keep the comparison bits intact when a face also performs REPLACE.
constexpr uint32_t MergeStencil(uint32_t test,uint32_t op,uint32_t compare,uint32_t write) {
    return ((test & compare) | (op & write & ~compare)) & 255u;
}

constexpr uint32_t ArrayExtent(uint32_t layers,uint32_t first,uint32_t last) {
    if (layers<1024 || first>=layers || last>=layers) return layers;
    return (first>last?first:last)+1;
}

// Full depth interval, uncompressed Z mask. Use the same bits for reads and fills.
inline constexpr uint32_t FullDepth = 0xfffc000fu;
constexpr bool FogShader(uint64_t hash) {
    return uint32_t(hash >> 32) == 0x68c5b04eu;
}

// Use the draw's immutable snapshot. Never dereference the guest list here.
constexpr bool InvalidList(uint64_t hash, std::size_t user_words, std::span<const uint32_t> flat) {
    return uint32_t(hash) == 0x4418b57bu && user_words >= 2 &&
           flat.size() > 16 && flat[16] > 128;
}
} // namespace Shader::Tlou2
