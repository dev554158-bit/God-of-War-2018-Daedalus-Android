/* Pass a 48 kHz stereo AAC-LC ADTS sample with at least two frames. */
#include "runtime_videodec.c"
#include <assert.h>
uintptr_t runtime_lookup(const RuntimeExport *t,size_t n,const char *id){(void)t;(void)n;(void)id;return 0;}
int main(int argc,char **argv) {
    assert(argc==2);
    uint8_t data[8192],pcm[8193];
    FILE *file=fopen(argv[1],"rb"); assert(file);
    size_t size=fread(data,1,sizeof data,file);
    fclose(file);
    assert(size>14 && !aac_init(3));
    for (int mode=1;mode<=2;mode++) for (int format=1;format<=2;format++) {
        AacParams params={24,format,mode,3,2,0};
        AacInfo info={.size=20};
        AacItem in={.size=24},out={.size=24,.buf=pcm};
        AacCtrl ctrl={&params,&info,&in,&out};
        int id=aac_create(&ctrl,3);
        assert(id>0);
        unsigned pos=0;
        for (unsigned index=0;index<2;index++) {
            assert(pos+7<=size);
            uint8_t *p=data+pos;
            unsigned len=((p[3]&3)<<11)|(p[4]<<3)|(p[5]>>5);
            assert(len>7 && pos+len<=size);
            unsigned skip=mode==2?7:0;
            in.buf=p+skip; in.bytes=len-skip;
            out.bytes=4096*format;
            memset(pcm,0xcc,sizeof pcm);
            assert(!aac_decode(id,&ctrl));
            assert(in.bytes==len-skip && out.bytes==4096*format);
            assert(pcm[out.bytes]==0xcc && info.channels==2 && info.rate==48000 && !info.result);
            pos+=len;
        }
        assert(!aac_delete(id) && aac_delete(id)<0);
    }
    assert(!aac_term(3));
    puts("AAC raw and ADTS, float and S16, stereo 48kHz, 8 frames OK");
}
