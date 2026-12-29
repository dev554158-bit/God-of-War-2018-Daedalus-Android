#include "gpu/shadps4/shader_recompiler/ir/passes/tlou2_lights.h"
#include <cassert>
using namespace Shader::Tlou2;
int main() {
    static_assert(IsLightTable(true,184,404) && IsLightTable(true,184,396));
    static_assert(!IsLightTable(false,184,404) && !IsLightTable(true,180,404));
    static_assert(!IsLightTable(true,184,400));
    for (unsigned i=0;i<256;i++) {
        assert(HasImage(404,i)==bool((i >> 1) % 8));
        assert(HasImage(396,i)==bool((i >> 2) % 4));
    }
}
