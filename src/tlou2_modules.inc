/* Only expose guest imports already provided by the runtime. Never dlopen a guest path. */
static const char *const guest_libs[]={
    "libkernel","libSceRtc","libSceHttp","libSceSsl","libSceAudioOut","libSceAudiodec",
    "libSceVideodec","libSceJpegEnc","libSceJpegDec","libScePngDec","libSceSystemService",
    "libSceImeDialog","libSceAppContent","libScePad","libSceUserService","libSceSaveData"
};
#define GUEST_LIB_COUNT (sizeof guest_libs/sizeof *guest_libs)
static ABI int32_t guest_module(const char *path,uint64_t size,const void *args,uint32_t flags,
                                 const void *opt,int32_t *result) {
    if (!path || size || args || flags || opt) return (int32_t)0x80020016;
    const char *base=strrchr(path,'/');
    base=base?base+1:path;
    for (size_t i=0;i<GUEST_LIB_COUNT;i++) {
        size_t n=strlen(guest_libs[i]);
        if (!strncmp(base,guest_libs[i],n) && (!strcmp(base+n,".prx") || !strcmp(base+n,".sprx"))) {
            if (result) *result=0;
            return 0x4000+(int32_t)i;
        }
    }
    fprintf(stderr,"TLOU2 unavailable guest module %.100s\n",base);
    return (int32_t)0x80020002;
}
static ABI int32_t guest_symbol(int handle,const char *symbol,uintptr_t *out) {
    if (!symbol || !out) return (int32_t)0x80020016;
    *out=0;
    unsigned index=(unsigned)handle-0x4000u;
    if (index>=GUEST_LIB_COUNT) return (int32_t)0x80020009;
    for (size_t i=0;i<sizeof import_names/sizeof *import_names;i++) {
        const char *lib=strchr(import_names[i].nid,'#');
        if (lib && !strcmp(lib+1,guest_libs[index]) && !strcmp(symbol,import_names[i].symbol)) {
            *out=runtime_resolve(import_names[i].nid,0);
            if (*out) return 0;
        }
    }
    return (int32_t)0x80020003;
}
