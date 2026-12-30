#include "runtime.h"
#include <stdio.h>
#include <assert.h>
#include <stdatomic.h>
#include <string.h>
#include "tlou2_unwind.inc"
int main(void) {
    uint32_t image[]={8,0,1,0,0x3b031b01,(uint32_t)-20,1,0,0};
    uintptr_t base=(uintptr_t)image,bounds[2]={1,1};
    runtime_guest_segment(0,base,sizeof image,(uint8_t*)image,sizeof image,5);
    GuestUnwind u={.size=sizeof u};
    assert(!guest_unwind(base+1,1,&u) && u.header==base+16 && u.frames==base && u.frame_size==16);
    assert(guest_unwind(base+sizeof image,1,&u)<0);
    assert(!guest_dtor_add(base) && atomic_load(&guest_ranges[0].destructors)==1);
    guest_dtor_drop(base); guest_dtor_drop(base);
    assert(!atomic_load(&guest_ranges[0].destructors));
    assert(!guest_memory_segment(bounds) && !bounds[0] && !bounds[1]);
    image[6]=UINT32_MAX;
    runtime_guest_segment(1,base,sizeof image,(uint8_t*)image,sizeof image,5);
    assert(!guest_ranges[1].info.header);
}
