static ABI int32_t disc_installed(const char *path,int64_t off,int64_t len,int *flags,int *a,int *b) {
    if (!path || off<0 || len<0 || !flags || !a || !b) return (int32_t)0x80020016;
    *flags=*a=*b=0;
    return 0;
}
/* Standard full-size panel in guest coordinates. Android draws its own keyboard. */
static ABI int32_t ime_panel(const void *param,const void *ext,uint32_t *w,uint32_t *h) {
    (void)ext;
    if (!param || !w || !h) return (int32_t)0x80bc0031;
    *w=793; *h=628;
    return 0;
}
/* The offline process cannot replace the running executable. */
static ABI int32_t service_exec(const char *path) {
    fprintf(stderr,"TLOU2 LoadExec unavailable: %.120s\n",path?path:"(null)");
    return (int32_t)0x8002002d;
}
