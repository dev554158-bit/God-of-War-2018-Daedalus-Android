#include "runtime_services.c"
#include <assert.h>
int main(void) {
    for (int i=0;i<300;i++) {
        int ctx=http_begin(),tmpl=http_template(ctx);
        assert(ctx>0 && tmpl>0);
        assert(!http_ssl_callback(tmpl,0x1cdbce0,0));
        assert(http_find(tmpl)->callback==0x1cdbce0);
        if (!i) {
            unsigned char data[0x580]={0};
            HttpBlob blob={data,sizeof data};
            const HttpBlob *ca=&blob;
            assert(http_cert(ctx,1,NULL,NULL,NULL)==HTTP_VALUE);
            assert(!http_cert(ctx,1,&ca,NULL,NULL) && http_find(ctx)->ca_count==1);
            assert(http_fail()==HTTP_NETWORK);
        }
        if (i&1) assert(!http_release(tmpl));
        assert(!http_release(ctx) && http_ssl_callback(tmpl,1,0)==HTTP_BAD_ID);
    }
    char arena[128],out[128];
    const char *url="https://user:test@[::1]:9443/a?x=1#f";
    HttpUri u={0};
    uint64_t n=0;
    assert(!http_parse(NULL,url,NULL,&n,0) && n<=sizeof arena);
    assert(http_parse(&u,url,arena,NULL,n-1)==HTTP_POOL && !u.path);
    assert(!http_parse(&u,url,arena,NULL,n) && u.port==9443 && !strcmp(u.host,"[::1]"));
    assert(!http_build(NULL,&n,0,&u,255) && n==strlen(url)+1);
    assert(http_build(out,NULL,n-1,&u,255)==HTTP_SIZE);
    assert(!http_build(out,NULL,n,&u,255) && !strcmp(out,url));
    assert(http_parse(&u,"https://host:65536",arena,NULL,sizeof arena)==HTTP_URL);
    assert(!http_parse(&u,"https://host:443/a",arena,NULL,sizeof arena));
    assert(!http_build(out,NULL,sizeof out,&u,255) && !strcmp(out,"https://host/a"));
    puts("Offline HTTP and URI tests OK");
}
