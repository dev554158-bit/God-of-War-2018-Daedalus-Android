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
    printf("Retail memory neo=%d extended=%d sdk=0x%" PRIx64 " usable_flex=%" PRIu64 " bytes\n",
           neo,extended,sdk,requested);
    return 0;
}
