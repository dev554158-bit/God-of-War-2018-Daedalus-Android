#include "gpu/shadps4/shader_recompiler/tlou2_gpu.h"
#include "gpu/shadps4/shader_recompiler/ir/passes/tlou2_lights.h"
#include <cassert>
using namespace Shader::Tlou2;
int main() {
    struct Image {
        uint64_t guest_size;
        struct { bool is_volume,is_block; } props;
        struct { unsigned width,height; } size;
    };
    constexpr Image flat{128*72*4,{false,false},{128,72}};
    constexpr Image fog{128*72*64*4,{true,false},{128,72}};
    static_assert(SeparateAllocation(fog,flat) && !SeparateAllocation(flat,fog));
    static_assert(!SeparateAllocation(flat,flat));
    static_assert(KeepHistory(true,true,8,7) && !KeepHistory(true,true,8,6));
    static_assert(!KeepHistory(true,false,8,7) && !KeepHistory(false,true,8,8));
    static_assert(!KeepHistory(true,true,0,~uint64_t{0}));
    static_assert(ArrayExtent(4096,2,9)==10 && ArrayExtent(128,0,1)==128);
    static_assert(ArrayExtent(4096,4096,1)==4096 && ArrayExtent(1024,30,0)==31);
    for(unsigned i=0;i<256;i++)for(unsigned j=0;j<256;j++){
        auto ref=MergeStencil(0xa5,0x5a,i,j);
        assert((ref&i)==(0xa5&i) && (ref&j&~i)==(0x5a&j&~i));
    }
    static_assert(IsLightTable(true,184,404) && IsLightTable(true,184,396));
    static_assert(!IsLightTable(false,184,404) && !IsLightTable(true,180,404));
    static_assert(!IsLightTable(true,184,400));
    for (unsigned i=0;i<256;i++) {
        assert(HasImage(404,i)==bool((i >> 1) % 8));
        assert(HasImage(396,i)==bool((i >> 2) % 4));
    }
}
