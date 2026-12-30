// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "driver_cache_file.h"
#include <unordered_set>

namespace Gow196 {
namespace fs = std::filesystem;
using Tag = std::uint64_t;
using Vulkan::DriverCacheFile::Checksum;

// Only used by the serial offline process. Never skip creation of live handles.
struct Progress {
    std::unordered_set<Tag> prior, done;
    Tag profile{};
    bool enabled{};

    static Tag Mix(Tag state, Tag key) { return (state ^ key) * 1099511628211ull; }

    void Restore(const fs::path& dir, Tag snapshot, Tag active) {
        enabled = true;
        profile = active;
        prior.clear();
        done.clear();
        if (!snapshot) return;
        std::ifstream in(dir/"completed196");
        Tag saved{}, signature{}, count{}, key{}, check{};
        if (!(in >> saved >> signature >> count) || saved != snapshot || signature != profile) return;
        Tag sum = Mix(snapshot, profile);
        std::unordered_set<Tag> keys;
        for (Tag i=0; i<count; ++i) {
            if (!(in >> key) || !keys.insert(key).second) return;
            sum = Mix(sum,key);
        }
        if (!(in >> check) || check != sum || !(in >> std::ws).eof()) return;
        prior.swap(keys);
        std::fprintf(stderr,"GOW196 restored keys=%zu\n", prior.size());
    }

    bool Reuse(Tag key) {
        if (!enabled || !prior.contains(key)) return false;
        done.insert(key);
        return true;
    }

    void Save(const fs::path& dir, Tag snapshot) const {
        if (!enabled || done.empty()) return;
        auto tmp = dir/"completed196.tmp";
        std::ofstream out(tmp,std::ios::trunc);
        out << snapshot << ' ' << profile << ' ' << done.size() << '\n';
        Tag sum = Mix(snapshot,profile);
        for (auto key : done) {
            out << key << '\n';
            sum = Mix(sum,key);
        }
        out << sum << '\n';
        out.close();
        std::error_code ec;
        if (out) fs::rename(tmp,dir/"completed196",ec);
        if (!out || ec)
            std::fprintf(stderr,"GOW_CACHE_WARNING phase=index errno=%d\n",ec ? ec.value() : errno);
        else std::fprintf(stderr,"GOW196 saved keys=%zu\n",done.size());
    }
};
inline Progress progress;
inline fs::path directory;
inline Tag snapshot{};
}
