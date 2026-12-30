// SPDX-License-Identifier: GPL-2.0-or-later
#include "shader_recompiler/gow188_decode.h"
#include <cstdio>
#include <cassert>
#include <algorithm>
#include <chrono>
using namespace Shader::Gcn;
using Shader::Wad137::Mixed188;

int main(int argc,char** argv) {
    std::vector<GcnInst> out;
    constexpr u32 end=0xbf810000, missing=0xfffffffeu, packed=0xfffffffdu;
    const u32 words[]{end,end,end,end};
    const u32 mixed[]{missing,missing,missing,missing};
    assert(Mixed188(words,mixed,nullptr,0,out) && out.size()==4);
    const u32 bad[]{missing,1,missing,missing};
    assert(!Mixed188(words,bad,nullptr,0,out) && out.empty());
    const u32 truncated[]{packed,4,0xffffff};
    assert(!Mixed188(words,truncated,nullptr,0,out));
    const u32 invalid[]{packed,0xffffffffu,0};
    assert(!Mixed188(words,invalid,nullptr,0,out));
    const u32 good[]{packed,8,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff};
    const u32 program[]{end,end,end,end,end,end,end,end};
    assert(Mixed188(program,good,nullptr,0,out) && out.size()==8);
    if(argc<2)return 0;
    auto file=std::fopen(argv[1],"rb");
    assert(file);
    u32 header[5];
    assert(fread(header,4,5,file)==5 && header[1]==sizeof(GcnInst));
    std::vector<unsigned char> dict(header[1]*header[3]);
    assert(fread(dict.data(),1,dict.size(),file)==dict.size());
    size_t tested=0,reused=0,total=0,skipped=0;
    for(u32 i=0;i<header[2];++i) {
        u32 row[4];
        assert(fread(row,4,4,file)==4 && row[2]<=65536 && row[3]<=row[2]);
        std::vector<u32> code(row[2]+8),ids(row[3]);
        assert(fread(code.data(),4,row[2],file)==row[2]);
        assert(fread(ids.data(),4,row[3],file)==row[3]);
        if(ids[0]==0xffffffffu){ ++skipped; continue; }
        assert(Mixed188({code.data(),row[2]},ids,dict.data(),header[3],out));
        GcnDecodeContext decoder{};
        GcnCodeSlice slice(code.data(),code.data()+row[2]);
        size_t pos=0;
        while(!slice.atEnd()) {
            auto ref=decoder.decodeInstruction(slice);
            assert(pos<out.size());
            auto& value=out[pos];
            assert(std::memcmp(&ref,&value,sizeof(value))==0);
            u32 id=0;
            if(ids[0]==packed) std::memcpy(&id,(unsigned char*)(ids.data()+2)+3*pos,3);
            else id=ids[pos];
            reused+=id<header[3];
            ++pos;
        }
        assert(pos==out.size());
        total+=pos;
        ++tested;
    }
    printf("tested=%zu skipped=%zu instructions=%zu reused=%zu\n",tested,skipped,total,reused);
    fclose(file);
}
