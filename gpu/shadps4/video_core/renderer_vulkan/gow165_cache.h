// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "driver_cache_file.h"
#include <chrono>
#include <cstdio>
#include <utility>
#include <atomic>

namespace Gow165 {
namespace fs = std::filesystem;
namespace Driver = Vulkan::DriverCacheFile;

// Only a completed standard offline run may produce this link. The primary is
// published by replacement, so later gameplay never modifies the snapshot.
inline bool Publish(const fs::path& dir) {
    std::error_code error;
    const auto tmp = dir / "offline165.tmp";
    fs::remove(tmp, error);
    if (error) return false;
    fs::create_hard_link(dir / "0.bin", tmp, error);
    if (error) return false;
    fs::rename(tmp, dir / "offline165.bin", error);
    if (error) return false;
    fs::remove(tmp, error); // same inode on a repeated publication
    return true;
}

inline std::vector<std::uint8_t> Take(const fs::path& dir, const Driver::Identity& id) {
    std::error_code error;
    const auto saved = dir / "offline165.bin";
    if (fs::is_symlink(saved,error) || error || !fs::is_regular_file(saved,error) || error)
        return {};
    // Consume the link before entering Vulkan. A failed or interrupted restore
    // must get a clean retry. Never remove the primary or import live.bin.
    auto bytes = Driver::Load(saved,id);
    if (!fs::remove(saved,error) || error) return {};
    return bytes;
}

template<class Profile>
inline std::vector<std::uint8_t> TakeProfile(const fs::path& dir, const Driver::Identity& id,
                                             const Profile& active) {
    const auto path = dir.parent_path().parent_path() / "profile.bin";
    std::error_code error;
    if (fs::is_symlink(path,error) || error || fs::file_size(path,error)!=sizeof(Profile) || error)
        return {};
    Profile prior{};
    std::ifstream file(path,std::ios::binary);
    if (!file.read(reinterpret_cast<char*>(&prior),sizeof(prior)) || prior!=active) return {};
    return Take(dir,id);
}

// A game snapshot is never an imported recipe or an offline proof.
// Admit it only once per checkpoint, after checking both identities.
template<class Profile>
inline std::vector<std::uint8_t> Played181(const fs::path& dir, const Driver::Identity& id,
                                         const Profile& active, const char* name="0.bin") {
    const auto profile=dir.parent_path().parent_path()/"profile.bin";
    const auto file=dir/name;
    std::error_code ec;
    if (fs::is_symlink(profile,ec) || ec || fs::file_size(profile,ec)!=sizeof(Profile) || ec ||
        fs::is_symlink(file,ec) || ec || !fs::is_regular_file(file,ec) || ec) return {};
    Profile prior{};
    std::ifstream in(profile,std::ios::binary);
    if (!in.read(reinterpret_cast<char*>(&prior),sizeof(prior)) || prior!=active) return {};
    auto bytes=Driver::Load(file,id);
    if (bytes.empty()) return {};
    const auto tag=Driver::Checksum(bytes);
    const auto marker=dir/"attempt181";
    std::uint64_t old{};
    if (std::ifstream(marker)>>old && old==tag) return {};
    std::ofstream mark(marker,std::ios::trunc);
    mark<<tag;
    mark.close();
    if (!mark) return {};
    return bytes;
}

// MIN/MAX blends can require an extra draw. Leave their existing synchronous
// decision in place, including all depth/stencil and write-mask checks.
template<class Control>
constexpr bool CanDefer(const Control& c) {
    using F = decltype(c.color_func);
    return !c.enable || ((c.color_func != F::Min && c.color_func != F::Max) &&
        (!c.separate_alpha_blend || (c.alpha_func != F::Min && c.alpha_func != F::Max)));
}

template<class Ticket,class Counter>
inline const auto& Wait(const Ticket& ticket,Counter& wait_ns) {
    using namespace std::chrono;
    const auto start = steady_clock::now();
    const auto& value = ticket.get();
    const auto us = duration_cast<microseconds>(steady_clock::now() - start).count();
    wait_ns.fetch_add(us*1000,std::memory_order_relaxed);
    static std::atomic<unsigned long long> total{}, count{};
    const auto sum = total.fetch_add(us, std::memory_order_relaxed) + us;
    const auto n = count.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n == 1 || n % 128 == 0 || us >= 2000)
        std::fprintf(stderr,"GOW165 recorder tickets=%llu waitUs=%lld sumUs=%llu\n",
                     n, static_cast<long long>(us), sum);
    return value;
}
}
