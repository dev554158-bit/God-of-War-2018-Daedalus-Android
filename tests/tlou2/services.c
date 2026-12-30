#include "runtime_services.c"
#include <assert.h>
static int32_t guest_errno;
int32_t *runtime_errno(void){return &guest_errno;}
int main(void) {
    assert(!remote_init() && !share_init() && !party_init() && offline_active==7);
    assert(!share_term() && !remote_term() && !party_term() && !offline_active);
    uint8_t st[6]={8,0,0,0,1,55};
    assert(!stream_status(st) && !st[4] && st[5]==55 && st[0]==8);
    int32_t net=0;
    assert(!netctl_result(1,&net) && net==NET_CTL_NOT_CONNECTED);
    assert(offline_socket()==-1 && guest_errno==51);
    uint32_t port; uint8_t mute=0; float volume=0;
    assert(!voice_port(NULL,&port) && !voice_mute(port,1));
    assert(!voice_muted(port,&mute) && mute && !voice_gain(port,0.25f));
    assert(!voice_volume(port,&volume) && volume==0.25f);
    assert(!voice_delete(port) && voice_muted(port,&mute)<0);
    assert(!signin_init() && signin_status()==1 && !signin_term());
    assert(!invite_init() && invite_status()==1 && !invite_term());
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
