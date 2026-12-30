#include "runtime_videodec.c"
#include <assert.h>
uintptr_t runtime_lookup(const RuntimeExport *t,size_t n,const char *id){(void)t;(void)n;(void)id;return 0;}
int main(void) {
    JConfig cfg={8,0};
    uint64_t work[256];
    JWork *w=NULL;
    uint8_t src[32*32*4]={0},dst[8192];
    for (unsigned i=0;i<sizeof src;i+=4) src[i]=255;
    uint32_t info[2];
    JParams p={src,dst,sizeof src,sizeof dst,32,32,128,0,0,1,2,90,0};
    assert(j_query(&cfg)==sizeof work && !j_create(&cfg,(JWork*)work,sizeof work,&w));
    assert(!j_encode(w,&p,info) && info[0]>20 && info[1]==32);
    assert(fwrite(dst,1,info[0],stdout)==info[0]);
    p.capacity=1;
    assert(j_encode(w,&p,info)==J_SIZE && !info[0]);
    assert(!j_delete(w) && j_encode(w,&p,info)==J_HANDLE);
}
