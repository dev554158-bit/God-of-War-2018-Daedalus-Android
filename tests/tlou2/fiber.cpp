// Reuse the Bionic dispatcher simulation, including continuation ownership.
#define main migration_suite
#include "../test_fiber_bionic.cpp"
#undef main
#define TLOU2_FIBER_POOL
static unsigned char image[0x36b3488];
#include "tlou2_fiber.h"

int main() {
    alignas(128) unsigned char objects[100][640]{};
    alignas(16) u64 frame[16]{};
    frame[9]=0xabc;
    frame[10]=reinterpret_cast<uintptr_t>(&Entry);
    GuestRegs regs{};
    alignas(16) unsigned char scheduler[0x1400]{};
    GuestRegs init{};
    init.gpr[GUEST_RAX]=(uintptr_t)scheduler;
    init.gpr[GUEST_R15]=(uintptr_t)objects;
    memcpy(image+0x36b3480,&init.gpr[GUEST_RAX],8);
    uintptr_t results=(uintptr_t)frame;
    memcpy(scheduler+0x1310,&results,8);
    nd_store(&init);
    uintptr_t base;
    assert(nd_results==results);
    nd_reload(&init);
    memcpy(&base,scheduler+0x1300,8);
    assert(base==(uintptr_t)objects && init.rip==14);
    regs.gpr[GUEST_RBP]=reinterpret_cast<uintptr_t>(frame+16);
    auto pool=static_cast<unsigned char*>(runtime_low_map(100u<<20,PROT_READ|PROT_WRITE));
    assert(pool);
    for (unsigned i=0;i<100;++i) {
        auto f=reinterpret_cast<OrbisFiber*>(base+640*i);
        regs.gpr[GUEST_R14]=reinterpret_cast<uintptr_t>(f);
        regs.gpr[GUEST_RBX]=reinterpret_cast<uintptr_t>(pool+(i<<20));
        regs.gpr[GUEST_R12]=(i<36?512u:64u)<<10;
        regs.rip=0x328a;
        tlou2_create_fiber(&regs);
        assert(regs.rip==0x32ea && regs.gpr[GUEST_RAX]==0);
        assert(f->entry==Entry && f->arg_on_initialize==0xabc);
        assert(f->size_context==regs.gpr[GUEST_R12] && f->flags&FiberFlags::SetFpuRegs);
        assert(sceFiberRun(f,0,nullptr)==0);
        Dispatch();
        assert(sceFiberReturnToThread(0,nullptr)==0);
        Dispatch();
        assert(sceFiberFinalize(f)==0);
    }
    regs.gpr[GUEST_RBX]++;
    regs.rip=0x328a;
    tlou2_create_fiber(&regs);
    assert(regs.rip==0x32ea && regs.gpr[GUEST_RAX]==u32(ORBIS_FIBER_ERROR_ALIGNMENT));
    memset(scheduler+0x1300,0,8);
    nd_reload(&init);
    memcpy(&base,scheduler+0x1300,8);
    assert(!base);
    munmap(pool,100u<<20);
    unsigned char blank[0x3309]{};
    assert(!tlou2_fiber_match(blank,sizeof(blank)) && !tlou2_fiber_match(blank,1));
    std::puts("TLOU2 fiber setup, dispatch, return, finalize and error propagation OK");
}
