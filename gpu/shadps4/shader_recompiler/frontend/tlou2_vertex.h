// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include "shader_recompiler/frontend/fetch_shader.h"
#include "shader_recompiler/tlou2_gpu.h"
#include "gow3_toggles.h"

namespace Shader::Tlou2 {
// A job may retire a descriptor page between command decode and draw recording.
// Restrict fault recovery to one trivially copyable descriptor, before format conversion.
inline bool ReadVertex(const Info& info, unsigned reg, unsigned offset, AmdGpu::Buffer& dst) {
    const auto words = info.UserData();
    if (reg == IR::NumScalarRegs) {
        if (offset > words.size() || words.size() - offset < sizeof(dst) / sizeof(u32)) return false;
        std::memcpy(&dst, words.data() + offset, sizeof(dst));
        return true;
    }
    if (reg >= words.size() || words.size() - reg < 2) return false;
    u64 base;
    std::memcpy(&base, words.data() + reg, sizeof(base));
    base &= 0xffffffffffULL;
    const u64 addr = base + u64(offset) * sizeof(u32);
    if (!base || addr + sizeof(dst) > (1ULL << 40)) return false;
    sigjmp_buf recovery;
    auto* prior = runtime_fault_recover;
    if (sigsetjmp(recovery, 0)) {
        runtime_fault_recover = prior;
        return false;
    }
    runtime_fault_recover = &recovery;
    // Keep the handler visible across the potentially faulting load under optimization.
    std::atomic_signal_fence(std::memory_order_seq_cst);
    std::memcpy(&dst, reinterpret_cast<const void*>(addr), sizeof(dst));
    std::atomic_signal_fence(std::memory_order_seq_cst);
    runtime_fault_recover = prior;
    return true;
}

// Freeze validated descriptors for the duration of the draw. Reuse scratch storage
// on the draw worker, with a private fallback for a nested recording.
class VertexScope {
    static inline thread_local Gcn::FetchShaderSnapshot scratch{};
    static inline thread_local bool busy{};
    std::optional<Gcn::FetchShaderSnapshot> nested;
    std::optional<Gcn::ScopedFetchShaderSnapshot> binding;
    bool owner{};
public:
    template<class Supported>
    bool Capture(const Info& vs, const Gcn::FetchShaderData& fetch, Supported supported) {
        if (fetch.attributes.empty()) return true;
        auto& snapshot = busy ? nested.emplace() : scratch;
        owner = !busy;
        busy = true;
        snapshot.info = &vs;
        snapshot.fetch = fetch;
        snapshot.buffers.clear();
        for (const auto& attribute : fetch.attributes) {
            const auto buffer = attribute.GetSharp(vs);
            if (!supported(buffer)) return false;
            snapshot.buffers.push_back(buffer);
        }
        binding.emplace(snapshot);
        return true;
    }
    ~VertexScope() {
        binding.reset();
        if (owner) busy = false;
    }
};
}
