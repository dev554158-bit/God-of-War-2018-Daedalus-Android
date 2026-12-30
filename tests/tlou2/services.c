#include "runtime_services.c"
#include <assert.h>
int main(void) {
    int32_t color=-1;
    assert(user_color(2,&color)<0 && color==-1 && user_color(1,NULL)<0);
    assert(!user_color(1,&color) && !color);
    uint16_t ids[]={0,48,76,77};
    playgo_handle=1;
    assert(playgo_prefetch(0,ids,1,3)==PLAYGO_BAD_HANDLE);
    assert(playgo_prefetch(1,NULL,1,3)==PLAYGO_BAD_POINTER);
    assert(playgo_prefetch(1,ids,0,3)==PLAYGO_BAD_SIZE);
    assert(playgo_prefetch(1,ids,1,3)==(int32_t)0x80B20005);
    playgo_chunks=77;
    assert(playgo_prefetch(1,ids,3,1)==(int32_t)0x80B20010);
    assert(playgo_prefetch(1,ids,4,3)==PLAYGO_BAD_CHUNK);
    assert(!playgo_prefetch(1,ids,3,3));
}
