/* PNG/JPEG ABI based on shadPS4's libpng/pngdec.h and jpeg/jpegdec.h.
 * Guest work memory only holds configuration. The Android decoder is per-call. */
#ifndef IMAGE_HEADER_TEST
#include <android/imagedecoder.h>
#include <android/bitmap.h>
#endif
#define PNG_ERR ((int32_t)0x80690000)
#define JPG_ERR ((int32_t)0x80650000)
typedef struct { uint32_t size,mode,width; } PicConfig;
typedef struct { uint32_t tag,width; } PicHandle;
typedef struct { const uint8_t *data; uint32_t len; uint16_t mode,ratio; } PicSource;
typedef struct { uint32_t w,h; uint16_t color,bits; uint32_t flags; } PngInfo;
typedef struct { uint32_t w,h; uint16_t color,count; uint8_t ids[4],sampling[4]; uint32_t mode,required,ow,oh; } JpgInfo;
typedef struct { const uint8_t *data; uint8_t *dst; uint32_t len,cap; uint16_t fmt,alpha; uint32_t pitch; } PngDecode;
typedef struct { const uint8_t *data; uint8_t *dst; void *aux; uint32_t len,cap,aux_size; uint16_t mode,ratio,fmt,alpha; uint32_t pitch; } JpgDecode;
_Static_assert(sizeof(JpgInfo)==36 && sizeof(JpgDecode)==48 && sizeof(PngDecode)==32,"image ABI");
static uint32_t pic_be(const uint8_t *p) {
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|(p[2]<<8)|p[3];
}
static ABI int32_t png_header(const PicSource *s,PngInfo *out) {
    if (!s || !s->data || !out) return PNG_ERR+1;
    const uint8_t *p=s->data;
    if (s->len<33 || memcmp(p,"\211PNG\r\n\032\n",8) || pic_be(p+8)!=13 || memcmp(p+12,"IHDR",4)) return PNG_ERR+16;
    const uint8_t color[]={2,0,3,4,18,0,19};
    if (p[25]>6 || !color[p[25]] || !pic_be(p+16) || !pic_be(p+20)) return PNG_ERR+16;
    *out=(PngInfo){pic_be(p+16),pic_be(p+20),color[p[25]],p[24],p[28]?1u:0u};
    for (size_t i=33;i+12<=s->len;) {
        const uint32_t n=pic_be(p+i);
        if (n>s->len-i-12 || !memcmp(p+i+4,"IDAT",4)) break;
        if (!memcmp(p+i+4,"tRNS",4)) out->flags|=2;
        i+=12u+n;
    }
    return 0;
}
static ABI int32_t jpg_header(const PicSource *s,JpgInfo *out) {
    if (!s || !s->data || !out) return JPG_ERR+1;
    const uint8_t *p=s->data;
    unsigned r=s->ratio?s->ratio:1;
    if ((r&(r-1)) || r>8) return JPG_ERR+3;
    if (s->len<4 || p[0]!=255 || p[1]!=216) return JPG_ERR+16;
    for (size_t i=2;i+4<=s->len;) {
        if (p[i++]!=255) break;
        while (i<s->len && p[i]==255) ++i;
        if (i+3>s->len) break;
        unsigned marker=p[i++],n=(p[i]<<8)|p[i+1];
        if (n<2 || n>s->len-i || marker==218) break;
        if (marker>=192 && marker<=194) {
            if (n<8 || p[i+7]>4 || !p[i+7] || n<8+3*p[i+7]) break;
            unsigned h=(p[i+3]<<8)|p[i+4],w=(p[i+5]<<8)|p[i+6];
            if (!w || !h) break;
            *out=(JpgInfo){.w=w,.h=h,.color=p[i+7]==1?2:1,.count=p[i+7],
                .mode=s->mode,.required=marker==194?2:0,.ow=(w+r-1)/r,.oh=(h+r-1)/r};
            for (unsigned k=0;k<out->count;++k) {
                out->ids[k]=p[i+8+3*k]; out->sampling[k]=p[i+9+3*k];
            }
            return 0;
        }
        i+=n;
    }
    return JPG_ERR+16;
}
static int32_t pic_query(const PicConfig *c,int32_t tag) {
    if (!c || c->size!=12 || !c->width || c->width>65535) return tag+3;
    return tag==PNG_ERR?64:(int32_t)((((c->width+31)&~31u)|16u)*(c->mode==2?166:54)+0x7360);
}
#define PIC_INTERFACE(prefix,tagcode) \
static ABI int32_t prefix##_query(const PicConfig *c) { return pic_query(c,tagcode); } \
static ABI int32_t prefix##_create(const PicConfig *c,void *mem,uint32_t len,PicHandle **out) { \
    int32_t n=pic_query(c,tagcode); if (n<0) return n; \
    if (!mem || !out || (uintptr_t)mem%4) return tagcode+1; \
    if (len<(uint32_t)n) return tagcode+2; \
    *out=mem; **out=(PicHandle){(uint32_t)tagcode,c->width}; return 0; \
} \
static ABI int32_t prefix##_delete(PicHandle *h) { \
    if (!h || h->tag!=(uint32_t)tagcode) return tagcode+4; \
    h->tag=0; return 0; \
}
PIC_INTERFACE(png,PNG_ERR)
PIC_INTERFACE(jpg,JPG_ERR)
#undef PIC_INTERFACE
#ifndef IMAGE_HEADER_TEST
static int32_t pic_pixels(PicHandle *h,int32_t tag,const PngDecode *p,uint32_t w,uint32_t height,int alpha) {
    if (!h || h->tag!=(uint32_t)tag) return tag+4;
    if (!p->dst || w>h->width || w>32767 || height>32767 || p->fmt>1) return tag+3;
    uint32_t pitch=p->pitch?p->pitch:w*4;
    if (pitch<4*w || (uint64_t)pitch*height>p->cap) return tag+2;
    AImageDecoder *decoder=NULL;
    if (AImageDecoder_createFromBuffer(p->data,p->len,&decoder)) return tag+16;
    int failed=AImageDecoder_setAndroidBitmapFormat(decoder,ANDROID_BITMAP_FORMAT_RGBA_8888) ||
        AImageDecoder_setUnpremultipliedRequired(decoder,1) ||
        AImageDecoder_setTargetSize(decoder,w,height) ||
        AImageDecoder_decodeImage(decoder,p->dst,pitch,p->cap);
    AImageDecoder_delete(decoder);
    if (failed) return tag+18;
    if (!alpha || p->fmt) for (unsigned y=0;y<height;y++) {
        uint8_t *q=p->dst+(size_t)y*pitch;
        for (unsigned x=0;x<w;x++,q+=4) {
            if (p->fmt) { uint8_t t=q[0]; q[0]=q[2]; q[2]=t; }
            if (!alpha) q[3]=(uint8_t)p->alpha;
        }
    }
    return (int32_t)((w<<16)|height);
}
static ABI int32_t png_decode(PicHandle *h,const PngDecode *p,PngInfo *out) {
    if (!p) return PNG_ERR+1;
    PngInfo i;
    int32_t rc=png_header(&(PicSource){p->data,p->len,0,0},&i);
    if (rc) return rc;
    rc=pic_pixels(h,PNG_ERR,p,i.w,i.h,i.color>=18 || (i.flags&2));
    if (rc>=0 && out) *out=i;
    return rc;
}
static ABI int32_t jpg_decode(PicHandle *h,const JpgDecode *p,JpgInfo *out) {
    if (!p) return JPG_ERR+1;
    JpgInfo i;
    int32_t rc=jpg_header(&(PicSource){p->data,p->len,p->mode,p->ratio},&i);
    if (rc) return rc;
    PngDecode d={p->data,p->dst,p->len,p->cap,p->fmt,p->alpha,p->pitch};
    rc=pic_pixels(h,JPG_ERR,&d,i.ow,i.oh,0);
    if (rc>=0 && out) *out=i;
    return rc;
}
#endif
