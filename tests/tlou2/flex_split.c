#include "runtime_memory.c"
#include <assert.h>
uintptr_t runtime_lookup(const RuntimeExport *table,size_t count,const char *name) { return 0; }
int32_t *runtime_errno(void){return &errno;}

// Reproduce the scheduler allocation pattern, varying the interior hole.
int main(int argc,char **argv) {
    assert(argc==2);
    uint64_t offset=atoi(argv[1])*ORBIS_MIB, total=106*ORBIS_MIB, hole=22*ORBIS_MIB;
    assert(offset>=2*ORBIS_MIB && offset+hole<=total);
    assert(!runtime_memory_configure_retail(1,1,206*ORBIS_MIB));
    assert(!runtime_charge_image(77447168));
    void *heap=(void*)0x1400000000ull, *stack[100];
    assert(!map_flexible(&heap,total,0x33,0));
    uintptr_t h=(uintptr_t)heap;
    volatile uintptr_t *jobs=(void*)(h+0x1300), *results=(void*)(h+0x1310);
    *jobs=h+0xc5080;
    *results=h+0x80000;
    for(uint64_t i=0;i<total;i+=PAGE) *(volatile unsigned char*)(h+i)=1+i/PAGE%251;
    assert(!direct_unmap((void*)(h+offset),hole));
    fprintf(stderr,"hole=%llu MiB jobs=%p results=%p\n",
            (unsigned long long)(offset/ORBIS_MIB),(void*)*jobs,(void*)*results);
    assert(*jobs==h+0xc5080 && *results==h+0x80000);
    assert(!kernel_mprotect((void*)(h+PAGE),PAGE,1));
    assert(!kernel_mprotect((void*)(h+PAGE),PAGE,3));
    for(int i=0;i<100;i++) {
        size_t n=i<36?524288:65536;
        stack[i]=(void*)(0x3600000000ull+i*ORBIS_MIB);
        assert(!map_flexible(&stack[i],n,0x33,0x90));
        assert(*(unsigned char*)stack[i]==0);
        memset(stack[i],i+1,n);
    }
    assert(*jobs==h+0xc5080 && *results==h+0x80000);
    for(uint64_t i=0;i<total;i+=PAGE) {
        if(i>=offset && i<offset+hole) continue;
        assert(*(volatile unsigned char*)(h+i)==1+i/PAGE%251);
        assert(vmas[vma_index(h+i)].phys==POOL_SIZE+vmas[vma_index(h+i)].start-h);
    }
    for(int i=0;i<100;i++) {
        assert(*(unsigned char*)stack[i]==i+1);
        assert(!direct_unmap(stack[i],i<36?524288:65536));
    }
    assert(!direct_unmap(heap,offset));
    if(offset+hole<total) assert(!direct_unmap((void*)(h+offset+hole),total-offset-hole));
    assert(!flexible_bytes);
    for(size_t i=0;i<sizeof flex_bitmap/sizeof *flex_bitmap;i++) assert(!flex_bitmap[i]);
    puts("100 stacks isolated, all retained pages intact, bitmap empty");
}
