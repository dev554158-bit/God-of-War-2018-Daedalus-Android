/* Guest layout and error codes per shadPS4 jpegenc.h. Guest owns the work area. */
typedef struct { uint32_t size,attr; } JConfig;
typedef struct { uintptr_t self; uint32_t capacity; } JWork;
typedef struct {
    const uint8_t *src;
    uint8_t *dst;
    uint32_t bytes,capacity,width,height,stride;
    uint16_t format,mode,color;
    uint8_t sampling,quality;
    int32_t restart;
} JParams;
_Static_assert(sizeof(JParams)==48,"jpeg ABI");
#define J_ADDR ((int32_t)0x80650101)
#define J_SIZE ((int32_t)0x80650102)
#define J_PARAM ((int32_t)0x80650103)
#define J_HANDLE ((int32_t)0x80650104)
static ABI int32_t j_query(const JConfig *c) {
    if (!c) return J_ADDR;
    return c->size==8 && !c->attr ? 2048 : J_PARAM;
}
static ABI int32_t j_create(const JConfig *c,JWork *work,uint32_t size,JWork **out) {
    if (!work || !out || (uintptr_t)work%8) return J_ADDR;
    int32_t n=j_query(c);
    if (n<0) return n;
    if (size<(uint32_t)n) return J_SIZE;
    work->self=(uintptr_t)work; work->capacity=size; *out=work;
    return 0;
}
static ABI int32_t j_delete(JWork *w) {
    if (!w || w->self!=(uintptr_t)w) return J_HANDLE;
    w->self=0; return 0;
}
static ABI int32_t j_encode(JWork *w,const JParams *p,uint32_t *info) {
    if (!w || w->self!=(uintptr_t)w) return J_HANDLE;
    if (!p || !p->src || !p->dst || !info) return J_ADDR;
    info[0]=info[1]=0;
    if (!p->width || !p->height || p->width>65535 || p->height>65535 ||
        p->sampling>2 || p->mode>1 || p->restart || p->quality>100 || p->color!=1) return J_PARAM;
    if (p->format>1 && !(p->format==10 && !(p->width&1))) return J_PARAM;
    if (p->stride<p->width*(p->format==10?2u:4u) || p->stride>INT32_MAX ||
        (uint64_t)p->stride*p->height>p->bytes) return J_SIZE;
    const AVCodec *codec=avcodec_find_encoder(AV_CODEC_ID_MJPEG);
    AVCodecContext *ctx=codec?avcodec_alloc_context3(codec):NULL;
    AVFrame *frame=av_frame_alloc();
    AVPacket *packet=av_packet_alloc();

    int32_t rc=J_PARAM;
    if (!ctx || !frame || !packet) goto done;
    ctx->width=frame->width=p->width; ctx->height=frame->height=p->height;
    ctx->time_base=(AVRational){1,30};
    ctx->pix_fmt=p->sampling==2?AV_PIX_FMT_YUVJ420P:p->sampling?AV_PIX_FMT_YUVJ422P:AV_PIX_FMT_YUVJ444P;
    frame->format=ctx->pix_fmt;
    ctx->flags|=AV_CODEC_FLAG_QSCALE;
    ctx->global_quality=frame->quality=FF_QP2LAMBDA*(2+29*(100-(p->quality?p->quality:85))/100);
    if (avcodec_open2(ctx,codec,NULL)<0 || av_frame_get_buffer(frame,32)<0) goto done;
    /* Full-range BT.601. Average chroma over each block, including odd edges. */
    unsigned dx=p->sampling?2:1,dy=p->sampling==2?2:1;
    for (unsigned y=0;y<p->height;y+=dy) for (unsigned x=0;x<p->width;x+=dx) {
        int u=0,v=0,count=0;
        for (unsigned j=y;j<y+dy && j<p->height;j++) for (unsigned i=x;i<x+dx && i<p->width;i++) {
            const uint8_t *row=p->src+(size_t)j*p->stride;
            int l;
            if (p->format==10) {
                l=row[2*i]; u+=row[2*(i&~1u)+1]; v+=row[2*(i&~1u)+3];
            } else {
                const uint8_t *px=row+4*i;
                int r=px[p->format?2:0],g=px[1],b=px[p->format?0:2];
                l=(77*r+150*g+29*b+128)>>8;
                u+=(32768-43*r-85*g+128*b)>>8;
                v+=(32768+128*r-107*g-21*b)>>8;
            }
            frame->data[0][(size_t)j*frame->linesize[0]+i]=l;
            count++;
        }
        frame->data[1][(size_t)(y/dy)*frame->linesize[1]+x/dx]=u/count;
        frame->data[2][(size_t)(y/dy)*frame->linesize[2]+x/dx]=v/count;
    }
    if (avcodec_send_frame(ctx,frame)<0 || avcodec_receive_packet(ctx,packet)<0) goto done;
    if ((uint32_t)packet->size>p->capacity) { rc=J_SIZE; goto done; }
    memcpy(p->dst,packet->data,packet->size);
    info[0]=packet->size; info[1]=p->height; rc=0;
done:
    av_packet_free(&packet); av_frame_free(&frame); avcodec_free_context(&ctx);
    return rc;
}
