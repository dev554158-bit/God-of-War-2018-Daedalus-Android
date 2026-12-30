/* The linked image keeps its original .eh_frame and .eh_frame_hdr bytes.
 * Register them before applying guest page permissions and starting threads. */
typedef struct {
    uint64_t size;
    char name[256];
    uint64_t header,frames,frame_size,code,code_size;
} GuestUnwind;
_Static_assert(sizeof(GuestUnwind)==304,"guest unwind ABI");
static struct {
    GuestUnwind info;
    uintptr_t base,span;
    atomic_uint destructors;
} guest_ranges[17];
static uint32_t read_word11(const uint8_t *p) {
    uint32_t v;
    memcpy(&v,p,4);
    return v;
}
void runtime_guest_segment(unsigned index,uintptr_t base,size_t span,const uint8_t *p,size_t len,unsigned flags) {
    if (index>=17 || (uintptr_t)p<base || (uintptr_t)p-base>span || len>span-((uintptr_t)p-base)) return;
    guest_ranges[index].base=base;
    guest_ranges[index].span=span;
    GuestUnwind *info=&guest_ranges[index].info;
    info->size=sizeof(*info);
    snprintf(info->name,sizeof info->name,"%s",index==0?"eboot.bin":index==1?"libc.prx":index==2?"libSceFios2.prx":"module");
    if ((flags&1) && !info->code) { info->code=(uintptr_t)p; info->code_size=len; }
    if (!(flags&4) || flags&2 || info->header) return;
    /* Version 1, pcrel sdata4, udata4 count, datarel sdata4 entries.
     * Require a valid backward reference to a CIE and a zero terminator. */
    for (size_t i=0;i+12<=len;i+=4) {
        if (read_word11(p+i)!=0x3b031b01) continue;
        uint32_t count=read_word11(p+i+8);
        if (!count || count>(len-i-12)/8) continue;
        int64_t delta=(int32_t)read_word11(p+i+4);
        if (delta>=-12 || -delta>(int64_t)((uintptr_t)p+i+4-base)) continue;
        uintptr_t start=(uintptr_t)p+i+4+delta;
        if (start<info->code || !info->code || start-info->code>info->code_size ||
            info->code_size-(start-info->code)<8) continue;
        const uint8_t *first=(const uint8_t *)start;
        if (read_word11(first)<8 || read_word11(first+4)) continue;
        if (i>=4 && read_word11(p+i-4)) continue;
        size_t limit=info->code_size-(start-info->code),off=0;
        unsigned entries=0;
        while (limit-off>=4) {
            uint32_t bytes=read_word11(first+off);
            if (!bytes || bytes>limit-off-4) break;
            off+=bytes+4;
            entries++;
        }
        if (entries<count || limit-off<4 || read_word11(first+off)) continue;
        info->header=(uintptr_t)p+i;
        info->frames=start;
        info->frame_size=off+4;
        return;
    }
}
static int range_for_pc(uintptr_t pc) {
    for (int i=0;i<17;i++) if (pc>=guest_ranges[i].base && pc-guest_ranges[i].base<guest_ranges[i].span) return i;
    return -1;
}
static ABI int32_t guest_unwind(uintptr_t pc,int flags,GuestUnwind *out) {
    if (!out) return (int32_t)0x8002000e;
    if (out->size<sizeof *out || (flags!=1 && flags!=2)) return (int32_t)0x80020016;
    int i=range_for_pc(pc);
    if (i<0 || !guest_ranges[i].info.header) { memset(out,0,sizeof *out); return (int32_t)0x80020003; }
    *out=guest_ranges[i].info;
    return 0;
}
static ABI int32_t guest_dtor_add(uintptr_t pc) {
    int i=range_for_pc(pc);
    if (i<0) return -1;
    atomic_fetch_add(&guest_ranges[i].destructors,1);
    return 0;
}
static ABI void guest_dtor_drop(uintptr_t pc) {
    int i=range_for_pc(pc);
    if (i<0) return;
    unsigned n=atomic_load(&guest_ranges[i].destructors);
    while (n && !atomic_compare_exchange_weak(&guest_ranges[i].destructors,&n,n-1)) {}
}
/* libc skips frames in the optional external allocator's [begin,end) range.
 * This runtime uses libc's own allocator, with no guest allocator PRX. */
static ABI int32_t guest_memory_segment(uintptr_t *bounds) {
    if (!bounds) return (int32_t)0x8002000e;
    bounds[0]=bounds[1]=0;
    return 0;
}
