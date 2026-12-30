#include <stdint.h>
#include <string.h>
#include <assert.h>
#define ABI
#define IMAGE_HEADER_TEST
#include "tlou2_images.inc"
int main(void) {
    uint8_t png[45]={137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R',
        0,0,0,16,0,0,0,8,8,6,0,0,1};
    PngInfo p;
    PicSource s={png,sizeof png,0,0};
    assert(!png_header(&s,&p) && p.w==16 && p.h==8 && p.flags==1 && p.color==19);
    s.len=32;
    assert(png_header(&s,&p)<0);
    uint8_t jpg[]={255,216,255,192,0,11,8,0,5,0,7,1,1,17,0};
    JpgInfo j;
    s=(PicSource){jpg,sizeof jpg,0,2};
    assert(!jpg_header(&s,&j) && j.w==7 && j.h==5 && j.ow==4 && j.oh==3);
    for (unsigned i=0;i<sizeof jpg;i++) {
        s.len=i;
        assert(jpg_header(&s,&j)<0);
    }
    PicConfig config={12,0,128};
    PicHandle buf[8],*h;
    assert(png_query(&config)==sizeof buf);
    assert(png_create(&config,buf,1,&h)<0);
    assert(!png_create(&config,buf,sizeof buf,&h));
    assert(jpg_delete(h)<0 && !png_delete(h) && png_delete(h)<0);
}
