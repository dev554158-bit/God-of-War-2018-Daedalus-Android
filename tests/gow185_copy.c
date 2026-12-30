#include "../src/runtime.c"
#include <assert.h>
static int32_t error185;
int32_t *runtime_errno(void){return &error185;}
int32_t runtime_guest_errno(int n){return n;}
int main(void){
    char out[16]="unchanged", in[16]="correct";
    assert(!guest_memcpy((void*)0x4b6d100000ULL,(void*)0x297b090ULL,SIZE_MAX));
    assert(error185==EOVERFLOW);
    assert(!guest_memcpy(out,in,SIZE_MAX) && !strcmp(out,"unchanged"));
    assert(!guest_memmove(out,in,SIZE_MAX-1) && !strcmp(out,"unchanged"));
    assert(!guest_memset(out,0,SIZE_MAX) && !strcmp(out,"unchanged"));
    assert(!guest_memcpy(out,(void*)(UINTPTR_MAX-1),8) && error185==EFAULT);
    assert(!guest_memcpy(NULL,in,1));
    assert(guest_memcpy(out,NULL,0)==out);
    assert(guest_memcpy(out,in,8)==out && !strcmp(out,"correct"));
    assert(guest_memmove(out+1,out,8)==out+1 && !strcmp(out,"ccorrect"));
    assert(guest_memset(out,0,sizeof out)==out && !out[0]);
}
