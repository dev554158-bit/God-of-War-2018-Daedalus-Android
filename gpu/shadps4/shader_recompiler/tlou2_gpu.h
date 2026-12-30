// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <span>
#include <atomic>
#include <cstdio>

namespace Shader::Tlou2 {
inline bool Enabled() {
    static const bool active = [] {
        const char* value = std::getenv("DAEDALUS_TLOU2_GPU");
        return value && value[0] == '1' && !value[1];
    }();
    return active;
}

// Identify the unfinished boot packet even if the presentation counters never advance.
struct TlouBootPacket {
    const char* kind;
    unsigned id{};
    explicit TlouBootPacket(const char* label) : kind(label) {
        static std::atomic<unsigned> count{};
        if (!Enabled() || count.load(std::memory_order_relaxed)>=32) return;
        id=count.fetch_add(1,std::memory_order_relaxed)+1;
        std::fprintf(stderr,"TLOU2 record %u %s begin\n",id,kind);
    }
    ~TlouBootPacket() {
        if (id) std::fprintf(stderr,"TLOU2 record %u %s end\n",id,kind);
    }
};

// Only pipeline selection owns the command stream. Compiler workers and
// diagnostic replays must not submit or wait on their own work.
struct SrtScope {
    using Read = void(*)(void*,uint64_t,uint64_t);
    void* owner;
    Read read;
    SrtScope* previous;
    static inline thread_local SrtScope* current=nullptr;
    SrtScope(void* context,Read callback):owner(context),read(callback),previous(current) {
        if (Enabled()) current=this;
    }
    ~SrtScope() { current=previous; }
    SrtScope(const SrtScope&)=delete;
    static void Before(uint64_t address,uint64_t size) {
        constexpr uint64_t limit=1ull<<40;
        if (!current || !address || !size || address>=limit || size>limit-address) return;
        current->read(current->owner,address,size);
    }
};

inline bool OrderedFences() {
    static const bool enabled=[] {
        const char* setting=std::getenv("TLOU2_GPU_FENCES");
        return Enabled() && (!setting || setting[0]!='0');
    }();
    return enabled;
}

// A 2D alias of a volume is not the volume, even with equal row pitch.
// Small mip views and compressed images still use normal overlap resolution.
template<class Info>
constexpr bool SeparateAllocation(const Info& want,const Info& have) {
    if (!have.guest_size || want.guest_size/2 < have.guest_size) return false;
    if (want.props.is_volume && !have.props.is_volume) return true;
    return !want.props.is_block && !have.props.is_block &&
           (want.size.width/2 >= have.size.width || want.size.height/2 >= have.size.height);
}

constexpr bool KeepHistory(bool sampled,bool valid,uint64_t now,uint64_t last) {
    return sampled && valid && last<=now && now-last<=1;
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
