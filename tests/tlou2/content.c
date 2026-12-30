#include "runtime_content.c"
#include <assert.h>
const char *runtime_file_user_dir(void) { return "."; }
int main(void) {
    unsigned char init[32]={0}, boot[40], mount[16]={1};
    uint32_t profile[5]={3,7820}, hits=42;
    uint64_t kb=0;
    assert(addon_list(0,NULL,0,&hits)==(int32_t)0x80d90001 && hits==42);
    runtime_content_configure(profile);
    int32_t result=-1;
    assert(!module_with_arg(0xd7,0,NULL,0,&result) && result==0);
    assert(!module_loaded(0xd7) && !module_unload(0xd7));
    assert(module_with_arg(0xd7,1,NULL,0,NULL)==INVALID_ID);
    assert(!module_load(0xb4) && !content_init(init,boot));
    assert(!addon_list(7,NULL,0,&hits) && hits==0);
    assert(addon_list(8,NULL,0,&hits)==PARAMETER);
    assert(addon_mount(0,"extra",mount)==(int32_t)0x80d90005 && mount[0]==1);
    assert(addon_request(0,NULL)==PARAMETER);
    assert(download_space(mount,NULL)==PARAMETER && !download_space(mount,&kb) && kb>0);
    assert(!module_unload(0xb4) && download_space(mount,&kb)<0);
    puts("Offline AppContent lifecycle, empty list and free space OK");
}
