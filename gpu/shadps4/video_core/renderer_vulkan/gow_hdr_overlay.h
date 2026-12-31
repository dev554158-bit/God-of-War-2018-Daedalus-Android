// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <vector>

namespace GowHdrOverlay {
using U = std::uint32_t;

// Only the two premultiplied overlay samples. Their alpha multiplies the
// scene below them. Never apply this to %490 (signed scene depth).
// Preserve additive HDR highlights; reject nonfinite components and
// impossible transmission or extreme negative radiance. Neutral is (0,0,0,1).
inline bool matches(const std::vector<U>& code) {
    if(code.size()!=7187 || code[3]!=1125) return false;
    U hash=2166136261u;
    for(U w:code) hash=(hash^w)*16777619u;
    return hash==0xf533e3a1u;
}
inline bool insert(std::vector<U>& code) {
    if(code.size()<5 || code[0]!=0x07230203u) return false;
    U next=code[3], layers=0;
    std::vector<U> out(code.begin(),code.begin()+5);
    const U low=next++, high=next++, lower=next++, upper=next++, neutral=next++;
    bool constants=false;
    for(std::size_t i=5;i<code.size();) {
        const U n=code[i]>>16, op=code[i]&65535u;
        if(!n || i+n>code.size()) return false;
        if(!constants && op==54) {
            constants=true;
            out.insert(out.end(),{
                0x4002b,8,low,0xc1800000u, // -16, allow modest signed colour
                0x4002b,8,high,0x477fe000u, // largest finite binary16
                0x7002c,20,lower,low,low,low,31,
                0x7002c,20,upper,high,high,high,high,
                0x7002c,20,neutral,31,31,31,231});
        }
        out.insert(out.end(),code.begin()+i,code.begin()+i+n);
        if(op==88 && n==7 && code[i+1]==20 && (code[i+2]==454 || code[i+2]==475)) {
            const U orig=code[i+2], sample=next++, ge=next++, le=next++, ok=next++;
            const U all=next++, mask=next++;
            out[out.size()-n+2]=sample;
            out.insert(out.end(),{
                0x500be,23,ge,sample,lower, // FOrdGreaterThanEqual
                0x500bc,23,le,sample,upper, // FOrdLessThanEqual
                0x500a7,23,ok,ge,le,
                0x4009b,3,all,ok, // OpAll
                0x70050,23,mask,all,all,all,all,
                0x600a9,20,orig,mask,sample,neutral});
            layers |= orig==454 ? 1 : 2;
        }
        i+=n;
    }
    if(!constants || layers!=3) return false;
    out[3]=next;
    code.swap(out);
    return true;
}
}
