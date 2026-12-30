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

// The two instructions below store the array base and reload the scheduler
// before either loop. Never change a different revision or an existing pool.
static inline int tlou2_pool_match(const unsigned char *p,size_t size) {
    if (!p || size<0x36b3488) return 0;
    const uint32_t ranges[][3]={{0x6a0154,0x6a017d,0x5725c5c8},
        {0x6a092b,0x6a0971,0x13bc320e},{0x6a09f0,0x6a0a1d,0xf28107d7}};
    for(unsigned j=0;j<3;j++) {
        uint32_t h=2166136261u;
        for(uint32_t i=ranges[j][0];i<ranges[j][1];i++) h=(h^p[i])*16777619u;
        if (h!=ranges[j][2]) return 0;
    }
    return 1;
}
#ifdef TLOU2_FIBER_POOL
static uintptr_t nd_owner, nd_objects, nd_results;
static void nd_store(GuestRegs *r) {
    nd_owner=r->gpr[GUEST_RAX];
    nd_objects=r->gpr[GUEST_R15];
    memcpy(&nd_results,(void*)(nd_owner+0x1310),8);
    memcpy((void*)(nd_owner+0x1300),&nd_objects,8);
    fprintf(stderr,"TLOU2 fiber allocated=%p owner=%p\n",(void*)nd_objects,(void*)nd_owner);
    r->rip+=7;
}
static void nd_reload(GuestRegs *r) {
    uintptr_t owner,base;
    memcpy(&owner,image+0x36b3480,8);
    r->gpr[GUEST_RAX]=owner;
    r->rip+=7;
    if(!owner || owner!=nd_owner) return;
    memcpy(&base,(void*)(owner+0x1300),8);
    uintptr_t results;
    memcpy(&results,(void*)(owner+0x1310),8);
    // A damaged scheduler cannot be repaired by replacing just its first array.
    fprintf(stderr,"TLOU2 fiber before loop=%p results=%p owner=%p intact=%d\n",
            (void*)base,(void*)results,(void*)owner,
            base && results && base==nd_objects && results==nd_results);
}
#endif
