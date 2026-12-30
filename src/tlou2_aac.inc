/* libSceAudiodec AAC, separate from AJM. ABI from shadPS4 audiodec.h.
 * TLOU2 initializes codec 3 and requests two channels of interleaved float PCM. */
#include <pthread.h>
#define AAC_ERR(n) ((int32_t)(0x807f0000u+(n)))
typedef struct { uint32_t size,format,mode,frequency,channels,sbr; } AacParams;
typedef struct { uint32_t size,rate,channels,sbr; int32_t result; } AacInfo;
typedef struct { uint32_t size,pad; uint8_t *buf; uint32_t bytes,reserved; } AacItem;
typedef struct { AacParams *param; AacInfo *info; AacItem *au,*pcm; } AacCtrl;
_Static_assert(sizeof(AacItem)==24 && sizeof(AacCtrl)==32 && sizeof(AacInfo)==20,"Audiodec ABI");
typedef struct {
    AVCodecContext *codec;
    int32_t handle;
    uint32_t mode,format,channels;
} AacSlot;
static AacSlot aac_slots[16];
static pthread_mutex_t aac_lock=PTHREAD_MUTEX_INITIALIZER;
static int aac_ready;
static uint32_t aac_next;
static ABI int32_t aac_init(uint32_t type) {
    if (type!=3) return AAC_ERR(1);
    if (!avcodec_find_decoder(AV_CODEC_ID_AAC)) return AAC_ERR(0);
    pthread_mutex_lock(&aac_lock);
    int32_t rc=aac_ready?(int32_t)0x80930009:0;
    aac_ready=1;
    pthread_mutex_unlock(&aac_lock);
    return rc;
}
static ABI int32_t aac_term(uint32_t type) {
    if (type!=3) return AAC_ERR(1);
    pthread_mutex_lock(&aac_lock);
    for (unsigned i=0;i<16;i++) {
        avcodec_free_context(&aac_slots[i].codec);
        aac_slots[i].handle=0;
    }
    aac_ready=0;
    pthread_mutex_unlock(&aac_lock);
    return 0;
}
static ABI int32_t aac_create(AacCtrl *c,uint32_t type) {
    if (type!=3) return AAC_ERR(1);
    if (!c || !c->param || !c->info) return AAC_ERR(8);
    const AacParams *p=c->param;
    if (p->size!=24 && p->size!=28 && p->size!=32) return AAC_ERR(4);
    if (c->info->size!=20) return AAC_ERR(5);
    if (p->format!=1 && p->format!=2) return AAC_ERR(0x10);
    if (p->mode!=1 && p->mode!=2) return AAC_ERR(0x303);
    if (p->mode==2 && p->frequency>11) return AAC_ERR(0x300);
    if (p->channels!=1 && p->channels!=2) return AAC_ERR(0x304);
    if (p->sbr>1) return AAC_ERR(0x302);
    pthread_mutex_lock(&aac_lock);
    int32_t result=AAC_ERR(0);
    unsigned i=0;
    while (i<16 && aac_slots[i].codec) i++;
    if (aac_ready && i<16) {
        const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_AAC);
        AVCodecContext *ctx=avcodec_alloc_context3(codec);
        if (ctx && p->mode==2) {
            /* MPEG-4 AudioSpecificConfig, AAC LC. FFmpeg owns the padded copy. */
            ctx->extradata=av_mallocz(2+AV_INPUT_BUFFER_PADDING_SIZE);
            if (!ctx->extradata) avcodec_free_context(&ctx);
            else {
                unsigned bits=(2u<<11)|(p->frequency<<7)|(p->channels<<3);
                ctx->extradata[0]=(uint8_t)(bits>>8);
                ctx->extradata[1]=(uint8_t)bits;
                ctx->extradata_size=2;
            }
        }
        if (ctx && avcodec_open2(ctx,codec,NULL)>=0) {
            do { result=(int32_t)((++aac_next)&0x7fffffffu); } while (!result);
            aac_slots[i]=(AacSlot){ctx,result,p->mode,p->format,p->channels};
            c->info->result=0;
        } else avcodec_free_context(&ctx);
    }
    pthread_mutex_unlock(&aac_lock);
    return result;
}
static AacSlot *aac_get(int32_t handle) {
    for (unsigned i=0;i<16;i++) if (handle>0 && aac_slots[i].handle==handle) return &aac_slots[i];
    return NULL;
}
static ABI int32_t aac_delete(int32_t handle) {
    pthread_mutex_lock(&aac_lock);
    AacSlot *s=aac_get(handle);
    if (s) { avcodec_free_context(&s->codec); s->handle=0; }
    pthread_mutex_unlock(&aac_lock);
    return s?0:AAC_ERR(15);
}
static ABI int32_t aac_decode(int32_t handle,AacCtrl *c) {
    if (!c || !c->info || !c->au || !c->pcm) return AAC_ERR(8);
    AacItem *in=c->au,*out=c->pcm;
    if (c->info->size!=20 || in->size!=24 || out->size!=24) return AAC_ERR(4);
    if (!in->buf || !out->buf) return AAC_ERR(13);
    uint32_t bytes=in->bytes,capacity=out->bytes;
    if (!bytes || bytes==UINT32_MAX) return AAC_ERR(0x11);
    if (!capacity || capacity==UINT32_MAX) return AAC_ERR(0x12);
    pthread_mutex_lock(&aac_lock);
    AacSlot *s=aac_get(handle);
    int32_t rc=AAC_ERR(15);
    AVPacket *pkt=NULL;
    AVFrame *f=NULL;
    in->bytes=out->bytes=0;
    if (!s) goto done;
    rc=AAC_ERR(0x11);
    if (s->mode==1) {
        const uint8_t *a=in->buf;
        if (bytes<7 || a[0]!=255 || (a[1]&0xf6)!=0xf0) goto done;
        uint32_t n=((a[3]&3u)<<11)|(a[4]<<3)|(a[5]>>5);
        if (n<7 || n>bytes) goto done;
        bytes=n;
    }
    if (bytes>0x1867) goto done;
    rc=AAC_ERR(0);
    pkt=av_packet_alloc(); f=av_frame_alloc();
    if (!pkt || !f || av_new_packet(pkt,(int)bytes)<0) goto done;
    memcpy(pkt->data,in->buf,bytes);
    if (avcodec_send_packet(s->codec,pkt)<0) goto done;
    in->bytes=bytes;
    if (avcodec_receive_frame(s->codec,f)<0 || f->format!=AV_SAMPLE_FMT_FLTP) goto done;
    const unsigned channels=(unsigned)f->ch_layout.nb_channels;
    if (!channels || channels>s->channels || f->nb_samples<1 || f->nb_samples>2048) goto done;
    const unsigned width=s->format==2?4:2,required=width*channels*(unsigned)f->nb_samples;
    if (capacity<required) { rc=AAC_ERR(0x12); goto done; }
    for (int i=0;i<f->nb_samples;i++) for (unsigned k=0;k<channels;k++) {
        float x=((const float*)f->extended_data[k])[i];
        uint8_t *dst=out->buf+((unsigned)i*channels+k)*width;
        if (width==4) memcpy(dst,&x,4);
        else {
            float sample=x*32768.f;
            int16_t y=sample!=sample?0:sample>=32767.f?32767:sample<=-32768.f?-32768:(int16_t)sample;
            memcpy(dst,&y,2);
        }
    }
    out->bytes=required;
    c->info->channels=channels;
    c->info->rate=f->sample_rate;
    c->info->sbr=s->codec->profile==AV_PROFILE_AAC_HE || s->codec->profile==AV_PROFILE_AAC_HE_V2;
    rc=0;
done:
    c->info->result=rc;
    av_packet_free(&pkt);
    av_frame_free(&f);
    pthread_mutex_unlock(&aac_lock);
    return rc;
}
