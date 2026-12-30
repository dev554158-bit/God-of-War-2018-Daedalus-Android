/* Offline HTTP setup. ABI and URI flags follow shadPS4 network/http.h.
 * Keep guest callback addresses as data. No network, host certificate store
 * changes or callbacks on the disconnected transport. */
#ifdef _WIN32
#define http_casecmp _stricmp
#else
#include <strings.h>
#define http_casecmp strcasecmp
#endif
#define HTTP_BAD_ID ((int32_t)0x80431100)
#define HTTP_VALUE ((int32_t)0x804311fe)
#define HTTP_URL ((int32_t)0x80433060)
#define HTTP_POOL ((int32_t)0x80431022)
#define HTTP_SIZE ((int32_t)0x80431104)
typedef struct { int id,parent,ca_count; uintptr_t callback,arg; } HttpSlot;
static HttpSlot http_slots[128];
static HttpSlot *http_find(int id) {
    for (size_t i=0;i<128;i++) if (id>0 && http_slots[i].id==id) return &http_slots[i];
    return NULL;
}
static int32_t http_make(int parent) {
    int32_t ret=HTTP_POOL;
    pthread_mutex_lock(&lock);
    HttpSlot *ctx=http_find(parent);
    if (parent && (!ctx || ctx->parent)) ret=HTTP_BAD_ID;
    else for (size_t i=0;i<128;i++) if (!http_slots[i].id) {
        ret=next_id++;
        http_slots[i]=(HttpSlot){.id=ret,.parent=parent};
        break;
    }
    pthread_mutex_unlock(&lock);
    return ret;
}
static ABI int32_t http_begin(void) { return http_make(0); }
static ABI int32_t http_template(int ctx) { return ctx>0?http_make(ctx):HTTP_BAD_ID; }
static ABI int32_t http_release(int id) {
    pthread_mutex_lock(&lock);
    HttpSlot *slot=http_find(id);
    if (slot) for (size_t i=0;i<128;i++)
        if (http_slots[i].id==id || http_slots[i].parent==id) http_slots[i]=(HttpSlot){0};
    pthread_mutex_unlock(&lock);
    return slot?0:HTTP_BAD_ID;
}
static ABI int32_t http_ssl_callback(int id,uintptr_t cb,uintptr_t arg) {
    pthread_mutex_lock(&lock);
    HttpSlot *slot=http_find(id);
    if (slot) { slot->callback=cb; slot->arg=arg; }
    pthread_mutex_unlock(&lock);
    return slot?0:HTTP_BAD_ID;
}
typedef struct { const void *data; uint64_t size; } HttpBlob;
static ABI int32_t http_cert(int ctx,int count,const HttpBlob *const *ca,
                              const HttpBlob *client,const HttpBlob *key) {
    if (count<0 || count>256 || (count && !ca) || !!client!=!!key) return HTTP_VALUE;
    for (int i=0;i<count;i++) if (!ca[i] || !ca[i]->data || !ca[i]->size) return HTTP_VALUE;
    pthread_mutex_lock(&lock);
    HttpSlot *slot=http_find(ctx);
    int valid=slot && !slot->parent;
    if (valid) slot->ca_count=count;
    pthread_mutex_unlock(&lock);
    if (valid) fprintf(stderr,"TLOU2 offline HTTP configured ctx=%d ca_count=%d\n",ctx,count);
    return valid?0:HTTP_BAD_ID;
}
typedef struct {
    uint8_t opaque;
    char *scheme,*username,*password,*host,*path,*query,*fragment;
    uint16_t port;
    uint8_t reserved[10];
} HttpUri;
_Static_assert(sizeof(HttpUri)==80 && offsetof(HttpUri,port)==64,"URI ABI");
static ABI int32_t http_parse(HttpUri *out,const char *src,char *pool,uint64_t *need,uint64_t cap) {
    if (!src) return HTTP_URL;
    if ((!out || !pool) && !need) return HTTP_VALUE;
    const char *end=src+strnlen(src,65536);
    if (end-src==65536) return HTTP_URL;
    const char *start[7]={0};
    size_t len[7]={0};
    HttpUri u={0};
    const char *p=src,*sep=p+strcspn(p,":/?#");
    if (*sep==':') {
        if (sep==p || sep-p>32 || !isalpha((unsigned char)*p)) return HTTP_URL;
        for (const char *q=p;q<sep;q++)
            if (!isalnum((unsigned char)*q) && !strchr("+.-",*q)) return HTTP_URL;
        start[0]=p; len[0]=sep-p; p=sep+1;
    }
    if (p[0]=='/' && p[1]=='/') {
        p+=2;
        const char *a=p+strcspn(p,"/?#"),*at=memchr(p,'@',a-p);
        if (at) {
            const char *c=memchr(p,':',at-p);
            start[1]=p; len[1]=(c?c:at)-p;
            if (c) { start[2]=c+1; len[2]=at-c-1; }
            p=at+1;
        }
        const char *h;
        if (*p=='[') {
            h=memchr(p,']',a-p);
            if (!h) return HTTP_URL;
            h++;
        } else { h=memchr(p,':',a-p); if (!h) h=a; }
        if (h==p) return HTTP_URL;
        start[3]=p; len[3]=h-p;
        if (h<a) {
            if (*h++!=':' || h==a) return HTTP_URL;
            for (;h<a;h++) {
                if (!isdigit((unsigned char)*h)) return HTTP_URL;
                unsigned port=u.port*10u+(*h-'0');
                if (port>65535) return HTTP_URL;
                u.port=(uint16_t)port;
            }
        }
        p=a;
    } else u.opaque=1;
    start[4]=p; len[4]=strcspn(p,"?#"); p+=len[4];
    if (*p=='?') { start[5]=p; len[5]=strcspn(p,"#"); p+=len[5]; }
    if (*p=='#') { start[6]=p; len[6]=end-p; }
    uint64_t size=0;
    for (int i=0;i<7;i++) size+=len[i]+1;
    if (need) *need=size;
    if (!out || !pool) return 0;
    if (cap<size) return HTTP_POOL;
    char **parts[]={&u.scheme,&u.username,&u.password,&u.host,&u.path,&u.query,&u.fragment};
    for (int i=0;i<7;i++) {
        *parts[i]=pool;
        if (len[i]) memcpy(pool,start[i],len[i]);
        pool[len[i]]=0; pool+=len[i]+1;
    }
    *out=u;
    return 0;
}
static ABI int32_t http_build(char *out,uint64_t *need,uint64_t cap,const HttpUri *u,uint32_t flags) {
    if (!u) return HTTP_URL;
    if (!out && !need) return HTTP_VALUE;
    const char *scheme=u->scheme?u->scheme:"";
    char port[8]={0};
    if ((flags&4) && u->port && !(u->port==443 && !http_casecmp(scheme,"https")) &&
        !(u->port==80 && !http_casecmp(scheme,"http"))) snprintf(port,sizeof port,":%u",u->port);
    const int user=(flags&16) && u->username && *u->username;
    const int pass=(flags&32) && u->password && *u->password;
    const char *parts[]={(flags&1)?scheme:NULL,((flags&1)&&*scheme)?":":NULL,u->opaque?NULL:"//",
        user?u->username:NULL,pass?":":NULL,pass?u->password:NULL,(user||pass)?"@":NULL,
        (flags&2)?u->host:NULL,port,(flags&8)?u->path:NULL,(flags&64)?u->query:NULL,
        (flags&128)?u->fragment:NULL};
    uint64_t size=1;
    for (size_t i=0;i<sizeof parts/sizeof *parts;i++) if (parts[i]) size+=strlen(parts[i]);
    if (need) *need=size;
    if (!out) return 0;
    if (size>cap) return HTTP_SIZE;
    for (size_t i=0;i<sizeof parts/sizeof *parts;i++) if (parts[i]) {
        size_t n=strlen(parts[i]); memcpy(out,parts[i],n); out+=n;
    }
    *out=0;
    return 0;
}
