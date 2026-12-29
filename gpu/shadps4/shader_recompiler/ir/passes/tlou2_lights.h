// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>

namespace Shader::Tlou2 {
constexpr bool IsLightTable(bool buffer, uint32_t offset, uint32_t stride) {
    return buffer && offset == 184 && (stride == 404 || stride == 396);
}
// The packed flags at record byte 33 indicate whether an image is present.
// Reject the slot before reading its stale descriptor, leaving the snapshot zero.
constexpr bool HasImage(uint32_t stride, uint8_t flags) {
    return (flags & (stride == 404 ? 0x0e : 0x0c)) != 0;
}
}
