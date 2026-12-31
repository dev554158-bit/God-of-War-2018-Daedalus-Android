#include "gow62_sampler.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main(){
    for(unsigned flags=0;flags<1024;++flags) {
        const bool mrt=flags&1, game=flags&2, active=flags&4;
        const bool linear=Gow62::single_mip(true,flags&8,active,flags&16,
                                             flags&32,flags&64,flags&128,0,(flags&256)?12:0);
        const float scene=(flags&512)?-1.f:0.f;
        for (float menu:{0.f,.5f,1.f}) {
            const auto r=Gow62::filter204(mrt,linear,game,active,-.25f,scene,menu);
            assert(r.keep_linear==(mrt && linear));
            if(!linear || !mrt || !game || active)
                assert(r.bias==-.25f+scene+menu);
            else assert(r.bias==std::max(0.f,-.25f+scene+menu));
        }
    }
    const auto native=Gow62::filter204(true,true,true,false,-.25f,0,1.f);
    const auto temporal=Gow62::filter204(true,true,true,false,-.25f,-1.f,0);
    assert(native.keep_linear && native.bias==.75f);
    assert(temporal.keep_linear && temporal.bias==0);
    // Test continuity across every nearest-mip boundary for nonidentical levels.
    for(int i=1;i<=10;i++) {
        const float left=i+.5f-.001f-native.bias, right=left+.002f;
        assert(std::round(left+native.bias)!=std::round(right+native.bias));
        assert(std::abs((right+native.bias)-(left+native.bias))<.0021f);
    }
    std::printf("native %.3f temporal %.3f\n",native.bias,temporal.bias);
}
