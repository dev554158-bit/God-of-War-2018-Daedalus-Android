/* Loader only. Read relative pointer relocations before any GPU workers start. */
static int budget_ptr(const unsigned char *data, Segment *seg, uint64_t ns,
                      const Reloc *r, uint64_t nr, uint64_t at, uint64_t length, uint64_t *to) {
    uint64_t raw;
    if (!mapped(seg,ns,at,8)) return -1;
    memcpy(&raw,data+at,8);
    *to=0;
    for (uint64_t i=0;i<nr;i++) {
        if (r[i].target!=at) continue;
        if (*to || r[i].kind || !r[i].value || !mapped(seg,ns,r[i].value,length)) return -1;
        *to=r[i].value;
    }
    return !*to && raw ? -1 : 0;
}
/* The loader maps the ELF and PRX segments outside the flexible allocator.
 * Charge each occupied guest page once, ignoring linker alignment holes. */
static uint64_t resident_image_bytes(const Segment *seg,uint64_t ns) {
    const uint64_t page=16384;
    uint64_t bytes=0;
    for (uint64_t i=0;i<ns;i++) {
        if (!seg[i].size) continue;
        uint64_t at=seg[i].address & ~(page-1);
        uint64_t end=(seg[i].address+seg[i].size+page-1)&~(page-1);
        while (at<end) {
            uint64_t next=end,covered_to=at;
            for (uint64_t j=0;j<i;j++) {
                if (!seg[j].size) continue;
                uint64_t lo=seg[j].address & ~(page-1);
                uint64_t hi=(seg[j].address+seg[j].size+page-1)&~(page-1);
                if (lo<=at && hi>covered_to) covered_to=hi;
                if (lo>at && lo<next) next=lo;
            }
            if (covered_to>at) at=covered_to;
            else { bytes+=next-at; at=next; }
        }
    }
    return bytes;
}
static int retail_budget(const unsigned char *data, Segment *seg, uint64_t ns,
                         const Reloc *r, uint64_t nr, uint64_t proc, int neo) {
    uint64_t size,sdk,m=0,p=0,requested=UINT64_C(448)<<20;
    uint32_t magic;
    if (!mapped(seg,ns,proc,24)) return -1;
    memcpy(&size,data+proc,8);
    memcpy(&magic,data+proc+8,4);
    memcpy(&sdk,data+proc+16,8);
    if (magic!=0x4942524f || size<24) return -1;
    int extended=sdk>=0x5000000;
    if (size>=72 && budget_ptr(data,seg,ns,r,nr,proc+64,8,&m)) return -1;
    if (m) {
        uint64_t len;
        memcpy(&len,data+m,8);
        if (len<8) return -1;
        if (len>=24) {
            if (budget_ptr(data,seg,ns,r,nr,m+16,8,&p)) return -1;
            if (p) {
                memcpy(&requested,data+p,8);
                if (requested==UINT64_MAX) requested=UINT64_C(448)<<20;
            }
        }
        unsigned off=neo?24:40;
        if (!extended && len>=off+8) {
            if (budget_ptr(data,seg,ns,r,nr,m+off,1,&p)) return -1;
            extended=p && data[p]==1;
        }
    }
    if (runtime_memory_configure_retail(neo,extended,requested)) return -1;
    if (getenv("DAEDALUS_TLOU2_GPU") && !strcmp(getenv("DAEDALUS_TLOU2_GPU"),"1")) {
        uint64_t resident=resident_image_bytes(seg,ns);
        if (runtime_charge_image(resident)) return -1;
        printf("TLOU2 memory: requested=%" PRIu64 " image=%" PRIu64 " available=%" PRIu64 "\n",
               requested,resident,requested-resident);
        requested-=resident;
    }
    printf("Retail memory neo=%d extended=%d sdk=0x%" PRIx64 " usable_flex=%" PRIu64 " bytes\n",
           neo,extended,sdk,requested);
    return 0;
}
