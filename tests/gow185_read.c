#define pread fake_pread185
#include "../src/runtime_file.c"
#include <assert.h>
#include <sys/mman.h>
ssize_t fake_pread185(int fd,void *p,size_t n,off_t offset) {
    static int calls;
    if (fd!=42) { errno=EIO; return -1; }
    if (++calls==1 || calls==3) { errno=EINTR; return -1; }
    if (offset>=11) return 0;
    if (n>3) n=3;
    if (n>11-offset) n=11-offset;
    memcpy(p,"abcdefghijk"+offset,n);
    return n;
}
int main(void) {
    char *p=mmap((void*)0x1040000000ULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(p==(void*)0x1040000000ULL);
    strcpy(files[3].path,"/app0/stream.texpack");
    files[3].host=42;
    assert(asset_read(3,42,p,8,2,1)==8 && !memcmp(p,"cdefghij",8) && !p[8]);
    assert(asset_read(3,42,p,8,9,1)==2 && !memcmp(p,"jke",3));
    assert(asset_read(3,43,p,8,0,1)==-1 && errno==EIO);
    munmap(p,4096);
}
