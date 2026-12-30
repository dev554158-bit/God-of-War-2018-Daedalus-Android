#define __ANDROID__
#include "runtime_audio_bionic.c"
#include <assert.h>
uintptr_t runtime_lookup(const RuntimeExport *t,size_t n,const char *id){(void)t;(void)n;(void)id;return 0;}
int main(void){
    setenv("GOW3_AUDIO","none",1);
    A3Config c={40,256,0,1,2,0};
    uint32_t p,o,tmp;
    assert(!audio_init()&&!a3init(0)&&!a3open(255,&c,&p));
    int pad=audio_open(1,4,0,256,48000,0);
    assert(pad>0 && !audio_pad_mix(pad,16384));
    assert(audio_pad_mix(pad,-1)<0 && audio_pad_mix(pad,32769)<0);
    assert(ports[17].pad_mix==16384 && !audio_close(pad) && audio_pad_mix(pad,0)<0);
    assert(!a3reserve(p,&o)&&a3reserve(p,&tmp)<0);
    float sample[256]={0.75f},gain=0.5f;
    A3PCM pcm={1,0,sample,256};
    A3Attr a[]={{1,0,&pcm,sizeof(pcm)},{5,0,&gain,4}};
    assert(!a3attrs(p,o,2,a)&&!a3advance(p));
    assert(a3get(p)->pending[0]==0.375f && a3get(p)->pending[1]==0.375f);
    assert(!a3push(p,0)&&!a3free(p,o)&&a3free(p,o)<0);
    assert(!a3close(p)&&!a3term());
    puts("Audio3d: PCM, gain, advance, push, object capacity and release OK");
}
