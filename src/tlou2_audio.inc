// SPDX-License-Identifier: GPL-2.0-or-later
// Audio3d ABI from shadPS4. Android output is a stereo downmix.
#include <math.h>
#define AE(x) ((int32_t)(0x80ea0000u+(x)))
typedef struct {uint64_t size;uint32_t frames,rate,objects,depth,mode;} A3Config;
typedef struct {uint32_t id,pad;const void *data;uint64_t size;} A3Attr;
typedef struct {uint32_t format,pad;const void *data;uint32_t count;} A3PCM;
typedef struct {int used;float gain,pan;} A3Obj;
typedef struct {
    uint32_t frames,max;
    int sink,ready;
    float gain;
    A3Obj obj[1024];
    float mix[4096],pending[4096];
} A3Port;
static A3Port a3ports[4];
static pthread_mutex_t a3lock=PTHREAD_MUTEX_INITIALIZER;
static int a3started;
static A3Port *a3get(uint32_t id) {
    return id && id<=4 && a3ports[id-1].frames ? &a3ports[id-1]:NULL;
}
static ABI int32_t a3init(int64_t reserved) {
    if (reserved) return AE(4);
    pthread_mutex_lock(&a3lock);a3started=1;pthread_mutex_unlock(&a3lock);
    return 0;
}
static ABI int32_t a3open(int32_t user,const A3Config *c,uint32_t *id) {
    (void)user;
    if(!c||!id||c->size<12||!c->frames||c->frames>2048||(c->frames&255))return AE(4);
    pthread_mutex_lock(&a3lock);
    int r=a3started?AE(6):AE(7);
    for(unsigned i=0;a3started&&i<4;i++)if(!a3ports[i].frames){
        A3Port *p=&a3ports[i];memset(p,0,sizeof(*p));
        p->frames=c->frames;p->max=c->size>=20&&c->objects?c->objects:512;
        if(p->max>1024)p->max=1024;
        p->gain=1;p->sink=-1;*id=i+1;r=0;break;
    }
    pthread_mutex_unlock(&a3lock);return r;
}
static ABI int32_t a3close(uint32_t id) {
    pthread_mutex_lock(&a3lock);
    A3Port *p=a3get(id);
    if(p){if(p->sink>=0)audio_close(p->sink);p->frames=0;}
    pthread_mutex_unlock(&a3lock);return p?0:AE(2);
}
static ABI int32_t a3term(void){
    pthread_mutex_lock(&a3lock);a3started=0;pthread_mutex_unlock(&a3lock);
    for(unsigned i=1;i<=4;i++)a3close(i);
    return 0;
}
static ABI int32_t a3caps(uint32_t id,uint32_t *data,uint32_t *count){
    if(!count)return AE(4);
    pthread_mutex_lock(&a3lock);A3Port *p=a3get(id);pthread_mutex_unlock(&a3lock);
    if(!p)return AE(2);
    const uint32_t caps[]={1,5,7};
    uint32_t n=data&&*count<3?*count:3;
    if(data)memcpy(data,caps,n*4);
    *count=n;return 0;
}
static ABI int32_t a3reserve(uint32_t id,uint32_t *out){
    if(!out)return AE(4);
    pthread_mutex_lock(&a3lock);
    A3Port *p=a3get(id);int r=p?AE(6):AE(2);
    if(p)for(unsigned i=0;i<p->max;i++)if(!p->obj[i].used){
        p->obj[i]=(A3Obj){1,1,0};*out=i+1;r=0;break;
    }
    pthread_mutex_unlock(&a3lock);return r;
}
static int a3apply(A3Port *p,uint32_t obj,uint64_t count,const A3Attr *a){
    if(!p)return AE(2);
    if(!obj||obj>p->max||!p->obj[obj-1].used)return AE(3);
    A3Obj *o=&p->obj[obj-1];
    if(!a&&count==0){o->used=0;return 0;}
    if(!a||count>64)return AE(4);
    for(unsigned i=0;i<count;i++){
        if(a[i].id==7){o->gain=1;o->pan=0;}
        if((a[i].id==5||a[i].id==3)&&a[i].data&&a[i].size>=4){
            float v;memcpy(&v,a[i].data,4);
            if(!isfinite(v))return AE(4);
            if(a[i].id==5)o->gain=v;
            else o->pan=v>1?1:v< -1?-1:v;
        }
    }
    for(unsigned i=0;i<count;i++)if(a[i].id==1){
        if(!a[i].data||a[i].size<20)return AE(4);
        A3PCM pcm={0};memcpy(&pcm,a[i].data,20);
        if(pcm.format>1||(!pcm.data&&pcm.count))return AE(4);
        for(unsigned j=0;j<p->frames&&j<pcm.count;j++){
            float s=pcm.format?((const float*)pcm.data)[j]:((const int16_t*)pcm.data)[j]/32768.f;
            p->mix[2*j]+=s*o->gain*(o->pan>0?1-o->pan:1);
            p->mix[2*j+1]+=s*o->gain*(o->pan<0?1+o->pan:1);
        }
    }
    return 0;
}
static ABI int32_t a3attrs(uint32_t id,uint32_t obj,uint64_t n,const A3Attr *a){
    if(!a)return AE(4);
    pthread_mutex_lock(&a3lock);int r=a3apply(a3get(id),obj,n,a);pthread_mutex_unlock(&a3lock);return r;
}
static ABI int32_t a3free(uint32_t id,uint32_t obj){
    pthread_mutex_lock(&a3lock);int r=a3apply(a3get(id),obj,0,NULL);pthread_mutex_unlock(&a3lock);return r;
}
static ABI int32_t a3gain(uint32_t id,uint32_t attr,const void *v,uint64_t size){
    if((attr!=5&&attr!=0x10001)||!v||size<4)return AE(4);
    float g;memcpy(&g,v,4);if(!isfinite(g))return AE(4);
    pthread_mutex_lock(&a3lock);A3Port *p=a3get(id);if(p)p->gain=g;pthread_mutex_unlock(&a3lock);
    return p?0:AE(2);
}
static ABI int32_t a3advance(uint32_t id){
    pthread_mutex_lock(&a3lock);A3Port *p=a3get(id);
    if(p){memcpy(p->pending,p->mix,sizeof(p->mix));memset(p->mix,0,sizeof(p->mix));p->ready=1;}
    pthread_mutex_unlock(&a3lock);return p?0:AE(2);
}
static ABI int32_t a3push(uint32_t id,uint32_t blocking){
    pthread_mutex_lock(&a3lock);A3Port *p=a3get(id);
    int r=AE(2);
    if(p){
        if(p->sink<0)p->sink=audio_open(255,126,0,p->frames,48000,4);
        float *data=p->ready?p->pending:p->mix;
        for(unsigned i=0;i<2*p->frames;i++){
            float v=data[i]*p->gain;
            data[i]=!isfinite(v)?0:v>1?1:v< -1?-1:v;
        }
        r=p->sink<0?p->sink:output_port(p->sink,data,blocking!=0);
        memset(data,0,sizeof(p->mix));p->ready=0;
    }
    pthread_mutex_unlock(&a3lock);return r<0?r:0;
}
static ABI int32_t a3out_open(uint32_t id,int user,int type,int index,uint32_t frames,uint32_t hz,uint32_t format){
    pthread_mutex_lock(&a3lock);A3Port *p=a3get(id);
    int r=!p?AE(2):p->frames!=frames?AE(4):audio_open(user,type,index,frames,hz,format);
    pthread_mutex_unlock(&a3lock);return r;
}
static ABI int32_t a3outputs(const OutputParam *params,uint32_t count){
    int r=audio_outputs(params,count);return r<0?r:0;
}
#undef AE
