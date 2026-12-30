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
// v13, LP64. Each fixed-capacity vector ends with its uint64_t size.
// Compare the used prefix only. Never modify the serialized driver input.
inline bool Same181(const Bytes& a,const Bytes& b) {
    if (a.size()!=1612 || b.size()!=1612 || Read(a,0)!=13 || Read(b,0)!=13) return false;
    auto equal=[&](unsigned at,unsigned n){return !std::memcmp(a.data()+at,b.data()+at,n);};
    auto vector=[&](unsigned start,unsigned end,unsigned stride){
        const auto n=Read(a,end);
        return n<=32 && n==Read(b,end) && equal(start,unsigned(n)*stride);
    };
    return equal(56,304) && vector(360,872,16) && vector(880,1264,12) &&
           vector(1272,1528,8) && equal(1536,4) && equal(1544,56);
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
        for (unsigned i=0;i<16384 && out.size()<5120 &&
             input.read(reinterpret_cast<char*>(ids.data()),24);++i) {
            if (!rows.contains(ids[0]) || !rows.contains(ids[2])) continue;
            const auto& a=rows.at(ids[0]);
            const auto& c=rows.at(ids[2]);
            if (!Same181(a,c)) continue;
            if (ids[1]) {
                if (!rows.contains(ids[1])) continue;
                const auto& b=rows.at(ids[1]);
                if (Read(a,32)!=Read(b,32) || Read(b,8)!=Read(c,8) ||
                    !Same181(a,b) || std::memcmp(a.data()+1606,b.data()+1606,2) ||
                    std::memcmp(b.data()+1600,c.data()+1600,2)) continue;
            } else if (Read(a,32)==Read(c,32)) continue;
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
