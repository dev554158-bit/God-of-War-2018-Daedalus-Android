#pragma once
#include <stdint.h>
#include <stddef.h>

// Fingerprint the whole CreateFiber success path before using its register layout.
static inline int tlou2_fiber_match(const unsigned char *p,size_t size) {
    if (!p || size<0x3309) return 0;
    uint32_t h=2166136261u;
    for(size_t i=0x3260;i<0x3309;i++) h=(h^p[i])*16777619u;
    return h==0x1dfd5e95u;
}
