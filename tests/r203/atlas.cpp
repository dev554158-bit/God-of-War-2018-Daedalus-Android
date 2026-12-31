#include "shader_recompiler/gow203_atlas.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
struct Desc {
    struct { unsigned count{}; } table;
    unsigned is_array=1,is_atomic{},is_depth{},is_written{},needs_native{},is_r128{},
             post_op{},mip_fallback_mode{};
};
struct Sharp {
    unsigned type=12,depth=4095,width=255,height{},pitch=255,base_address=16,
             data_format=1,num_format{},tiling_index=8,pow2pad{},base_level{},
             last_level{},base_array{},last_array=4095,compression_en{};
};
struct FloatIR {
    float FPClamp(float x,float lo,float hi){return std::clamp(x,lo,hi);}
    float FPRoundEven(float x){return std::nearbyint(x);}
    float Imm32(float x){return x;}
    float FPAdd(float x,float y){return x+y;}
    float FPMul(float x,float y){return x*y;}
};
int main(){
    setenv("GOW2018_REQUIRE_PIPELINES","1",1);
    unsetenv("GOW203_NO_ATLAS");
    Desc d;
    Sharp t;
    { Gow203::Original guard; assert(!Gow203::map(d,t)); }
    for (auto field:{&Sharp::type,&Sharp::width,&Sharp::height,&Sharp::depth,&Sharp::pitch,
                     &Sharp::data_format,&Sharp::num_format,&Sharp::tiling_index,&Sharp::pow2pad,
                     &Sharp::base_level,&Sharp::last_level,&Sharp::base_array,&Sharp::last_array,
                     &Sharp::compression_en}) {
        auto altered=t;
        ++(altered.*field);
        assert(!Gow203::map(d,altered));
    }
    for (auto field:{&Desc::is_array,&Desc::is_atomic,&Desc::is_depth,&Desc::is_written,
                     &Desc::needs_native,&Desc::is_r128,&Desc::post_op,&Desc::mip_fallback_mode}) {
        auto altered=d;
        altered.*field ^= 1;
        assert(!Gow203::map(altered,t));
    }
    assert(Gow203::map(d,t) && t.type==9 && t.height==4095 && !t.depth && !t.last_array);
    assert(t.base_address==16 && !Gow203::map(d,t));
    FloatIR ir;
    for(unsigned y=0;y<4096;++y) {
        const float v=Gow203::row(ir,float(y));
        assert(v*4096.0f-0.5f==float(y));
        for(unsigned x=0;x<256;++x)
            assert(unsigned(v*4096.0f)*(t.pitch+1)+x==256*y+x);
    }
    assert(Gow203::row(ir,8191.f)==Gow203::row(ir,4095.f));
    assert(Gow203::row(ir,-1.f)==Gow203::row(ir,0.f));
    unsigned q[8],read=0,packed=0;
    while(std::fread(q,sizeof(q),1,stdin)==1) {
        Sharp s{q[3]>>28,q[4]&8191,q[2]&16383,(q[2]>>14)&16383,(q[4]>>13)&16383,
                q[0],(q[1]>>20)&63,(q[1]>>26)&15,(q[3]>>20)&31,(q[3]>>25)&1,
                (q[3]>>12)&15,(q[3]>>16)&15,q[5]&8191,(q[5]>>13)&8191,(q[6]>>21)&1};
        ++read;
        packed+=Gow203::map(d,s);
    }
    std::printf("atlas texels=1048576 descriptors=%u packed=%u\n",read,packed);
}
