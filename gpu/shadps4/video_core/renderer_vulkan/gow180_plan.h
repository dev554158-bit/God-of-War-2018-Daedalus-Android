// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <unordered_map>
#include <vector>

namespace Gow180 {
using Bytes = std::vector<std::uint8_t>;
using Id = std::uint64_t;
inline thread_local bool optional = false;
inline thread_local bool rejected = false;
inline Id Read(const Bytes& b, unsigned offset) {
    Id id;
    std::memcpy(&id,b.data()+offset,sizeof(id));
    return id;
}
struct Sources {
    std::unordered_map<Id,Bytes> rows;
    void Add(Id id, const Bytes& b) {
        if (b.size()!=1612 || Read(b,0)!=13 || !Read(b,8) || Read(b,16) ||
            Read(b,24) || !Read(b,32) || Read(b,40) || Read(b,48)) return;
        rows.try_emplace(id,b);
    }
    // Only use successful local records. Neither guesses nor imported
    // driver binaries can become witnesses in the same pass.
    template<class Hash>
    std::vector<Bytes> Plan(std::istream& input, Hash hash) const {
        std::vector<Bytes> out;
        std::unordered_map<Id,bool> seen;
        std::array<Id,3> ids{};
        for (unsigned i=0;i<16384 && out.size()<4228 &&
             input.read(reinterpret_cast<char*>(ids.data()),24);++i) {
            if (!rows.contains(ids[0]) || !rows.contains(ids[1]) || !rows.contains(ids[2])) continue;
            const auto& a=rows.at(ids[0]);
            const auto& b=rows.at(ids[1]);
            const auto& c=rows.at(ids[2]);
            // A830 can have new UBO masks. Verify each shared stage and
            // take the replacement vertex mask from its actual local module.
            if (Read(a,32)!=Read(b,32) || Read(b,8)!=Read(c,8) ||
                std::memcmp(a.data()+56,b.data()+56,1544) ||
                std::memcmp(b.data()+56,c.data()+56,1544) ||
                std::memcmp(a.data()+1606,b.data()+1606,2) ||
                std::memcmp(b.data()+1600,c.data()+1600,2)) continue;
            Bytes data=a;
            std::memcpy(data.data()+32,c.data()+32,8);
            std::memcpy(data.data()+1606,c.data()+1606,2);
            const Id key=hash(data);
            if (!rows.contains(key) && seen.emplace(key,true).second)
                out.emplace_back(std::move(data));
        }
        return out;
    }
};
} // namespace Gow180
