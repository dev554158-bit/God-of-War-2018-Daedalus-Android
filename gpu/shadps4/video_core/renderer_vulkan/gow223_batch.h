// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <utility>

namespace Gow223 {
// One producer owns the keys. Each worker writes one distinct result and
// the pool's Wait synchronizes all results before commit or slot reuse.
struct Batch {
    static constexpr unsigned Capacity = 16;
    struct Entry { std::uint64_t tag; bool success; };
    std::array<Entry, Capacity> entries{};
    unsigned count{}, queued{}, failed{};
    std::uint64_t tag{};

    template<class Pool, class Build>
    void Submit(Pool& pool, Build build) {
        auto* result = &entries.at(count++);
        *result = {tag, false};
        ++queued;
        pool.Push([result, build=std::move(build)]() mutable {
            result->success = build();
            return result->success;
        });
    }

    template<class Pool, class Commit>
    void Flush(Pool& pool, Commit commit) {
        if (!count) return;
        pool.Wait([] {});
        for (unsigned i=0; i<count; ++i) {
            const auto& e=entries[i];
            failed += !e.success;
            commit(e.tag,e.success);
        }
        count=0;
    }
};
}
