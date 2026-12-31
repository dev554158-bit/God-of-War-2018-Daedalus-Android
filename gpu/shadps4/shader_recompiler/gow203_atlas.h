// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdlib>
#include <cstdio>

namespace Gow203 {
// Reference compilation must reproduce the original fingerprint. The active
// compiler and the descriptor preparation workers always use the same mapping.
inline thread_local bool reference{};
struct Original {
    bool old=reference;
    Original() { reference=true; }
    ~Original() { reference=old; }
};
inline bool enabled() {
    static const bool game=(std::getenv("GOW2018_REQUIRE_PIPELINES") ||
                            std::getenv("GOW3_PRECOMPILE_ONLY")) &&
                           !std::getenv("GOW203_NO_ATLAS");
    return game && !reference;
}
// DisplayLinearAligned R8. The 256-byte slice is already an aligned row.
// No padding, rearrangement, truncation, address change or extra allocation.
template<class D, class T>
inline bool matches(const D& d,const T& t) {
    return t.type==12 && t.depth==4095 && t.width==255 && !t.height && t.pitch==255 &&
           t.base_address && t.data_format==1 && t.num_format==0 && t.tiling_index==8 &&
           !t.pow2pad && !t.base_level && !t.last_level && !t.base_array &&
           t.last_array==4095 && !t.compression_en && d.is_array && !d.table.count &&
           !d.is_atomic && !d.is_depth && !d.is_written && !d.needs_native && !d.is_r128 &&
           !unsigned(d.post_op) && !unsigned(d.mip_fallback_mode) && enabled();
}
template<class D, class T>
inline bool map(const D& d,T& t) {
    if (!matches(d,t)) return false;
    static thread_local unsigned mapped{};
    if (++mapped==1 || !(mapped & 65535))
        std::fprintf(stderr,"GOW203 atlas mappedSharp=%u width=256 height=4096 layers=1\n",mapped);
    t.type=9; // Color2D
    t.height=t.depth;
    t.depth=0;
    t.last_array=0;
    return true;
}
template<class IR, class Value>
inline auto row(IR& ir,Value layer) {
    const auto y=ir.FPClamp(ir.FPRoundEven(layer),ir.Imm32(0.0f),ir.Imm32(4095.0f));
    return ir.FPMul(ir.FPAdd(y,ir.Imm32(0.5f)),ir.Imm32(1.0f/4096.0f));
}
}
