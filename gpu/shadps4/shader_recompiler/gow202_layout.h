// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace Gow202 {
// The source is a validated ABI-12 InfoPersistent prefix, not a C++ object.
// Only move sanitized descriptor words. Never follow a pointer in the donor.
struct Layout {
    using U=std::uint32_t;
    std::span<const std::uint8_t> records;
    std::span<const U> words;
    std::vector<U> written;
    bool valid(U b,U i,U s) const {
        if (records.size()<10336 || b>40 || i>64 || s>16) return false;
        auto count=[&](unsigned at) {
            std::uint64_t n;
            std::memcpy(&n,records.data()+at,8);
            return n;
        };
        return count(2240)==b && count(9416)==i && count(10256)==s && !count(10280);
    }
    bool reset(std::vector<U>& dst,U n) {
        if (n<16 || n>65536) return false;
        dst.assign(n,0);
        written.assign(n,0);
        return true;
    }
    bool move(std::vector<U>& dst,U offset,U at,U mask=~U{}) {
        if (offset>=dst.size() || offset>=written.size() || at+2>records.size()) return false;
        std::uint16_t src;
        std::memcpy(&src,records.data()+at,2);
        if (src>=words.size()) return false;
        if ((dst[offset]^words[src]) & written[offset] & mask) return false;
        written[offset]|=mask;
        dst[offset]=(dst[offset]&~mask)|(words[src]&mask);
        return true;
    }
    template<class Fetch>
    bool copy(std::vector<U>& dst,const Fetch& f,unsigned base,unsigned slot) {
        const unsigned n=base==2248?8:4;
        const unsigned cap=base==2248?64:base?16:40;
        if (slot>=cap || f.offsets.size()!=n) return false;
        const unsigned at=base+slot*(base==2248?112:base?52:56);
        if (at+10*n>=records.size()) return false;
        for (unsigned j=0;j<n;++j) {
            if (!(f.load_mask>>j&1) || f.offsets[j]==0xffff) continue;
            if (!(records[at+10*n]>>j&1) || !move(dst,f.offsets[j],at+4*n+2*j)) return false;
        }
        return true;
    }
};
}
