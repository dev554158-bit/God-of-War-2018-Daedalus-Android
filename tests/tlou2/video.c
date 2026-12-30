#include "runtime_videodec.c"
#include <assert.h>
uintptr_t runtime_lookup(const RuntimeExport *t,size_t n,const char *id){(void)t;(void)n;(void)id;return 0;}
int main(void){
    VCSpec cfg={.size=72,.codec=1,.width=64,.height=48};
    VCMem mem={.size=72};VCSession *d=NULL;
    assert(vc_query(&cfg,&mem)==0 && mem.max>=64*48*3/2+120);
    assert(vc_create(&cfg,&mem,&d)==0);
    FILE *f=fopen("tests/data/tiny.h264","rb");assert(f);
    int lens[]={1253,40,12,12,12,22};
    uint8_t au[1536];unsigned frames=0;
    for(unsigned i=0;i<6;i++){
        size_t len=lens[i];
        assert(fread(au,1,len,f)==len);
        InputData in={sizeof(in),au,len,i,i,100+i};VCResult r={.size=24};
        assert(!vc_input(d,&in)&&!vc_input_done(d,&r)&&r.au==au);
        frames+=r.count;
    }
    fclose(f);
    assert(frames<=6&&!vc_finish(d));
    uint8_t pixels[8192]={0};uint32_t seen=0;
    for(unsigned i=0;i<6;i++){
        FrameBuffer fb={24,pixels,sizeof(pixels)};
        VCOut out={.size=i%2?48:56};
        assert(!vc_output(d,&fb)&&!vc_output_done(d,&out));
        assert(out.valid&&out.last==(i==5)&&out.width==64&&out.height==48);
        uint64_t data[15]={120};
        assert(!vc_picture(&out,data,NULL)&&data[4]>=100&&data[4]<106);
        seen|=1u<<(data[4]-100);
    }
    assert(seen==63&&!vc_reset(d)&&!vc_delete(d));
    puts("Vdecsw: six AVC pictures, B-frame metadata and EOS OK");
}
