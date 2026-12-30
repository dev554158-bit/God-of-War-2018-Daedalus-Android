// SPDX-License-Identifier: GPL-2.0-or-later
// Vdecsw ABI per shadPS4 c8cca106. Synchronous H.264 decode with separate
// FIFO completion queues. Frames are retained until the guest supplies NV12 storage.
#include <pthread.h>
#define VE(x) ((int32_t)(0x81510000u+(x)))
typedef struct {uint64_t size;uint32_t resource,codec,profile,level,width,height,dpb,depth;} VCSpec;
typedef struct {uint64_t size,cpu;void *c;uint64_t gpu;void *g;uint64_t shared;void *s;uint64_t max;uint32_t alignment,reserved;} VCMem;
typedef struct {uint64_t size,bytes;void *memory;} VCCompute;
typedef struct {uint64_t size;void *au;uint32_t count,pad;} VCResult;
typedef struct {uint64_t size;uint8_t valid,last,error,count;uint32_t codec,width,pitch,height,discard;void *ptr;uint64_t bytes;uint32_t fmt,stride;} VCOut;
_Static_assert(sizeof(VCOut)==56 && sizeof(VCMem)==72 && sizeof(VCResult)==24,"Vdecsw ABI");
enum {VCQ=32};
typedef struct {
    Ctrl ctrl;
    VCResult inputs[VCQ];
    FrameBuffer outputs[VCQ];
    AVFrame *frames[VCQ];
    unsigned ni,no,nf;
    int final;
} VCSession;
static pthread_mutex_t vc_lock=PTHREAD_MUTEX_INITIALIZER;
static VCSession *vc_slots[8];
static ABI int32_t vc_compute(VCCompute *m) {
    if(!m) return VE(0x102);
    if(m->size!=24) return VE(0x101);
    m->bytes=16u<<20; m->memory=NULL; return 0;
}
static ABI int32_t vc_allocate(const uint64_t *cfg,VCCompute *m,void **q) {
    if(!cfg||!m||!q) return VE(0x102);
    if(*cfg!=16||m->size!=24) return VE(0x101);
    if(!m->memory) return VE(0x105);
    *q=m->memory;return 0;
}
static ABI int32_t vc_release(void *q) {return q?0:VE(0x110);}
static ABI int32_t vc_query(const VCSpec *s,VCMem *m) {
    if(!s||!m) return VE(0x102);
    if((s->size!=72&&s->size!=80)||m->size!=72) return VE(0x101);
    if(s->codec!=1) return VE(0x204);
    uint32_t w=s->width,h=s->height;
    if(!w||!h||w==UINT32_MAX||h==UINT32_MAX){w=3840;h=2160;}
    if(w>8192||h>8192) return VE(0x20a);
    *m=(VCMem){.size=72,.cpu=16u<<20,.gpu=16u<<20,.shared=16u<<20,
        .max=(uint64_t)align(w,256)*align(h,16)*3/2+16384,.alignment=256};
    return 0;
}
static ABI int32_t vc_create(const VCSpec *s,const VCMem *m,VCSession **out) {
    if(!out||!s||!m) return VE(0x102);
    VCMem test={.size=m->size};
    int err=vc_query(s,&test);if(err)return err;
    VCSession *d=calloc(1,sizeof(*d));if(!d)return VE(0x100);
    ConfigInfo c={.this_size=sizeof(c)};ResourceInfo r={.this_size=sizeof(r)};
    if(videodec_create(&c,&r,&d->ctrl)){free(d);return VE(0x100);}
    pthread_mutex_lock(&vc_lock);
    for(unsigned i=0;i<8;i++) if(!vc_slots[i]){
        *out=vc_slots[i]=d;pthread_mutex_unlock(&vc_lock);
        fprintf(stderr,"TLOU2 video AVC decoder ready %ux%u\n",s->width,s->height);return 0;
    }
    pthread_mutex_unlock(&vc_lock);
    videodec_delete(&d->ctrl);free(d);return VE(0x100);
}
static int vc_collect(VCSession *d){
    Decoder *dec=d->ctrl.handle;
    while(d->nf<VCQ) {
        AVFrame *f=av_frame_alloc();if(!f)return VE(0x100);
        int r=avcodec_receive_frame(dec->codec,f);
        if(r<0){av_frame_free(&f);return r==AVERROR(EAGAIN)||r==AVERROR_EOF?0:VE(0x301);}
        d->frames[d->nf++]=f;
    }
    return 0;
}
static int vc_feed(VCSession *d,const InputData *in) {
    Decoder *dec=d->ctrl.handle;
    if(d->final) return VE(0x303);
    if(d->ni==VCQ||d->nf==VCQ)return VE(0x113);
    unsigned before=d->nf;
    AVPacket *p=dec->packet;
    if(in){
        if(in->this_size!=sizeof(*in))return VE(0x101);
        if(!in->au_data)return VE(0x10e);
        if(!in->au_size||in->au_size>64u<<20)return VE(0x10d);
        av_packet_unref(p);
        if(av_new_packet(p,(int)in->au_size)<0)return VE(0x100);
        memcpy(p->data,in->au_data,in->au_size);
        p->pts=in->pts_data;p->dts=in->dts_data;p->opaque=(void*)(uintptr_t)in->attached_data;
    }
    int r=avcodec_send_packet(dec->codec,in?p:NULL);
    av_packet_unref(p);
    if(r==AVERROR(EAGAIN)) return VE(0x113);
    if(r<0)return VE(0x301);
    if(!in)d->final=1;
    r=vc_collect(d);
    if(in)d->inputs[d->ni++]=(VCResult){24,in->au_data,d->nf-before,0};
    return r;
}
static int vc_take(VCSession *d,VCOut *out){
    if(!out)return VE(0x102);
    if(out->size!=48&&out->size!=56)return VE(0x101);
    if(!d->no)return VE(0x118);
    VCOut result={.size=out->size};
    if(!d->nf&&!d->final)return VE(0x117);
    FrameBuffer buf=d->outputs[0];
    if(d->nf){
        Decoder *dec=d->ctrl.handle;AVFrame *f=d->frames[0];
        if(f->width<=0||f->height<2||f->width>8192||f->height>8192)return VE(0x302);
        uint64_t n=(uint64_t)align(f->width,64)*align(f->height,16)*3/2;
        if(buf.frame_buffer_size<n+120)return VE(0x106);
        PictureInfo pi={.this_size=sizeof(pi)};
        av_frame_unref(dec->frame);av_frame_move_ref(dec->frame,f);
        if(picture(dec,&buf,&pi)){av_frame_move_ref(f,dec->frame);return VE(0x100);}
        result.valid=result.count=result.codec=1;
        result.width=pi.frame_width;result.pitch=result.stride=pi.frame_pitch;
        result.height=pi.frame_height;result.ptr=buf.frame_buffer;result.bytes=n;
        uint64_t meta[15]={120,1,pi.pts_data,(uint64_t)dec->frame->pkt_dts,pi.attached_data};
        memcpy((uint8_t*)result.ptr+n,meta,120);
        av_frame_free(&d->frames[0]);
        --d->nf;memmove(d->frames,d->frames+1,d->nf*sizeof(f));
        if(d->nf==VCQ-1)vc_collect(d);
    }
    --d->no;memmove(d->outputs,d->outputs+1,d->no*sizeof(buf));
    result.last=d->final&&!d->nf;
    memcpy(out,&result,result.size);return 0;
}
static int vc_request(VCSession *d,int op,void *p){
    pthread_mutex_lock(&vc_lock);
    unsigned slot=0;while(slot<8&&vc_slots[slot]!=d)++slot;
    int r=0;
    if(!d||slot==8)r=VE(0x103);
    else if(op<4&&!p)r=VE(0x102);
    else if(op==0)r=vc_feed(d,p);
    else if(op==1){
        if(((VCResult*)p)->size!=24)r=VE(0x101);
        else if(!d->ni)r=VE(0x116);
        else {*(VCResult*)p=d->inputs[0];--d->ni;memmove(d->inputs,d->inputs+1,d->ni*24);}
    }else if(op==2){
        FrameBuffer *fb=p;
        if(fb->this_size!=24)r=VE(0x101);
        else if(!fb->frame_buffer)r=VE(0x107);
        else if(d->no==VCQ)r=VE(0x114);
        else d->outputs[d->no++]=*fb;
    }else if(op==3)r=vc_take(d,p);
    else if(op==4)r=vc_feed(d,NULL);
    else{
        while(d->nf)av_frame_free(&d->frames[--d->nf]);
        d->ni=d->no=0;d->final=0;
        if(op==5)r=videodec_reset(&d->ctrl);
        else {vc_slots[slot]=NULL;r=videodec_delete(&d->ctrl);free(d);}
    }
    pthread_mutex_unlock(&vc_lock);return r;
}
static ABI int32_t vc_input(VCSession*d,void*p){return vc_request(d,0,p);}
static ABI int32_t vc_input_done(VCSession*d,void*p){return vc_request(d,1,p);}
static ABI int32_t vc_output(VCSession*d,void*p){return vc_request(d,2,p);}
static ABI int32_t vc_output_done(VCSession*d,void*p){return vc_request(d,3,p);}
static ABI int32_t vc_finish(VCSession*d){return vc_request(d,4,NULL);}
static ABI int32_t vc_reset(VCSession*d){return vc_request(d,5,NULL);}
static ABI int32_t vc_delete(VCSession*d){return vc_request(d,6,NULL);}
static ABI int32_t vc_picture(const VCOut *out,uint64_t *pic,uint64_t *second){
    (void)second;
    if(!out||!pic||!out->valid||!out->ptr||out->bytes>128u<<20)return VE(0x10f);
    if(*pic<8||*pic>120)return VE(0x101);
    memcpy(pic+1,(uint8_t*)out->ptr+out->bytes+8,*pic-8);return 0;
}
#undef VE
