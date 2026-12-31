// SPDX-License-Identifier: GPL-2.0-or-later
// c++ -std=c++20 -Igpu/shadps4 tests/gow_global_overlay.cpp -o /tmp/overlay
// Run with a private, original a78f6982 module as argv[1].
#include <cassert>
#include <fstream>
#include "shader_recompiler/gow203_atlas.h"
#include "video_core/renderer_vulkan/gow57_schedule.h"
#include "video_core/renderer_vulkan/gow197_memory.h"
struct Desc {
    bool is_array=true, is_atomic{}, is_depth{}, is_written{}, needs_native{}, is_r128{};
    unsigned post_op{}, mip_fallback_mode{};
    struct { unsigned count{}; } table;
};
struct Image {
    unsigned type=12, depth=4095, width=255, height=0, pitch=255, base_address=1;
    unsigned data_format=1,num_format=0,tiling_index=8,pow2pad{},base_level{},last_level{};
    unsigned base_array{},last_array=4095,compression_en{};
};
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    setenv("GOW2018_REQUIRE_PIPELINES","1",1);
    Image image;
    auto unsupported=[&](unsigned limit) {
        return image.width==255 && image.height==0 && image.last_array+1==4096 &&
            image.last_array+1>limit;
    };
    assert(unsupported(2048) && !unsupported(4096));
    {
        const Gow203::Original original{};
        assert(!Gow203::map(Desc{},image));
        assert(unsupported(2048) && !unsupported(4096));
    }
    assert(Gow203::map(Desc{},image));
    assert(image.height==4095 && image.type==9 && !unsupported(2048));
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<uint32_t> words(7187);
    assert(input.read(reinterpret_cast<char*>(words.data()),words.size()*4));
    assert(input.peek()==EOF && GowHdrOverlay::matches(words));
    auto other=words;
    other.back()^=1;
    assert(!GowHdrOverlay::matches(other));
    constexpr auto id=0xa78f6982u;
    assert(Gow57::candidate(id));
    Gow57::prepare(words,id);
    auto once=words;
    Gow57::prepare(words,id);
    assert(words==once);
    unsigned layers=0,scene=0;
    for(size_t i=5;i<words.size();) {
        const auto n=words[i]>>16, op=words[i]&65535;
        assert(n && n<=words.size()-i);
        if (op==169 && n==6 && (words[i+2]==454 || words[i+2]==475)) ++layers;
        if (op==88 && n==7 && words[i+2]==490) ++scene;
        i+=n;
    }
    assert(layers==2 && scene==1);
    using namespace Gow197;
    Pressure pressure;
    for (unsigned i=1;i<=3;++i) {
        pressure.update({0,600*MiB,true},i*250,i*10);
        assert(pressure.sustained()==(i==3));
    }
    pressure.update({0,1200*MiB,true},1000,40);
    assert(!pressure.sustained());
}
