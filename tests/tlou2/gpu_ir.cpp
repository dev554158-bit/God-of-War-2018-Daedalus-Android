// SPDX-License-Identifier: GPL-2.0-or-later
#include "shader_recompiler/ir/passes/tlou2_fog.h"
#include <cassert>
#include <array>
#include <cstdio>

#include "shader_recompiler/frontend/tlou2_vertex.h"
#include <csignal>
#include <sys/mman.h>
#include <unistd.h>

__thread sigjmp_buf* runtime_fault_recover = nullptr;
static void Recover(int sig) {
    if (runtime_fault_recover) siglongjmp(*runtime_fault_recover,1);
    _exit(128+sig);
}
static void TestVertex() {
    using namespace Shader;
    Info vs{};
    std::array<u32,4> data{};
    vs.user_data = data;
    AmdGpu::Buffer desc{};
    desc.data_format = 4;
    desc.num_records = 64;
    std::memcpy(data.data(), &desc, sizeof(desc));
    Gcn::VertexAttribute attr{};
    attr.sgpr_base = IR::NumScalarRegs;
    Gcn::FetchShaderData fetch{};
    fetch.attributes.push_back(attr);
    {
        Tlou2::VertexScope snapshot;
        assert(snapshot.Capture(vs,fetch,[](auto b){ return b.data_format == 4; }));
        data.fill(0);
        assert(attr.GetSharp(vs).num_records == 64);
    }
    assert(!attr.GetSharp(vs).num_records);
    assert(!Tlou2::ReadVertex(vs,3,0,desc));
    assert(!Tlou2::ReadVertex(vs,0,0,desc));
    assert(!Tlou2::ReadVertex(vs,IR::NumScalarRegs,1,desc));
#ifdef MAP_32BIT
    const auto page = sysconf(_SC_PAGESIZE);
    auto* mapping = mmap(nullptr,page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_32BIT,-1,0);
    assert(mapping!=MAP_FAILED);
    std::memcpy(data.data(),&mapping,sizeof(mapping));
    std::memcpy(mapping,&desc,sizeof(desc));
    assert(Tlou2::ReadVertex(vs,0,0,desc) && desc.num_records==64);
    assert(!mprotect(mapping,page,PROT_NONE));
    struct sigaction sa{}, prev{};
    sa.sa_handler = Recover;
    sa.sa_flags = SA_NODEFER;
    assert(!sigaction(SIGSEGV,&sa,&prev));
    sigjmp_buf prior;
    if (sigsetjmp(prior, 0)) std::abort();
    runtime_fault_recover=&prior;
    assert(!Tlou2::ReadVertex(vs,0,0,desc));
    assert(runtime_fault_recover==&prior);
    runtime_fault_recover=nullptr;
    assert(!sigaction(SIGSEGV,&prev,nullptr));
    assert(!munmap(mapping,page));
#endif
}

using namespace Shader;
using namespace Shader::IR;
int main(int argc, char**) {
    const bool active = argc > 1;
    assert(Tlou2::Enabled() == active);
    if (active) TestVertex();
    std::array<uint32_t,17> words{};
    constexpr uint64_t list = 0x123456784418b57bULL;
    for (unsigned n : {0u,127u,128u,129u,0xffffffffu}) {
        words[16]=n;
        assert(Tlou2::InvalidList(list,2,words)==(n>128));
        assert(!Tlou2::InvalidList(list,1,words));
        assert(!Tlou2::InvalidList(list,2,std::span(words).first(16)));
        assert(!Tlou2::InvalidList(list+1,2,words));
    }
    Info info{};
    Common::ObjectPool<Inst> pool(32);
    Block block(pool);
    Program p(info);
    p.blocks.push_back(&block);
    IREmitter ir(block);
    auto load=[&](Opcode op) {
        return &*block.PrependNewInst(block.end(),op,{ir.Imm32(1u),ir.Imm32(0u)});
    };
    auto* u=load(Opcode::LoadBufferU32);
    auto* f=load(Opcode::LoadBufferF32);
    auto* v=load(Opcode::LoadBufferFormatF32);
    auto* other=load(Opcode::LoadBufferU32x2);
    auto use=[&](Inst* inst,Opcode op) {
        return &*block.PrependNewInst(block.end(),op,{Value(inst),ir.Imm32(0u)});
    };
    auto* x=use(u,Opcode::IAdd32);
    auto* y=&*block.PrependNewInst(block.end(),Opcode::FPAdd32,{Value(f),ir.Imm32(0.f)});
    auto* z=use(v,Opcode::CompositeExtractF32x4);
    info.pgm_hash=0x1234567868c5b04eULL;
    assert(Tlou2::FoldFogReads(p)==0);
    info.pgm_hash=0x68c5b04e01234567ULL;
    assert(Tlou2::FoldFogReads(p)==(active?3u:0u));
    assert(Tlou2::FoldFogReads(p)==0);
    assert(other->GetOpcode()==Opcode::LoadBufferU32x2);
    if (active) {
        assert(x->Arg(0).U32()==0xfffc000fu);
        auto* vec=z->Arg(0).Inst();
        assert(vec->GetOpcode()==Opcode::CompositeConstructF32x4);
        for(auto* bitcast : {y->Arg(0).Inst(),vec->Arg(0).Inst()}) {
            assert(bitcast->GetOpcode()==Opcode::BitCastF32U32);
            assert(bitcast->Arg(0).U32()==0xfffc000fu);
        }
        for(unsigned i=1;i<4;i++) assert(vec->Arg(i).F32()==0.f);
    } else {
        assert(x->Arg(0).Inst()==u && y->Arg(0).Inst()==f && z->Arg(0).Inst()==v);
    }
    unsigned seen=0;
    assert(Shader::Tlou2::OrderedFences()==active);
    {
        Shader::Tlou2::SrtScope scope(&seen,[](void *ptr,uint64_t addr,uint64_t size) {
            assert(addr==0xfffffff0 && size==8);
            ++*static_cast<unsigned*>(ptr);
        });
        Shader::Tlou2::SrtScope::Before(0xfffffff0,8);
        Shader::Tlou2::SrtScope::Before((1ull<<40)-2,8);
        Shader::Tlou2::SrtScope::Before(0,100);
    }
    Shader::Tlou2::SrtScope::Before(0xfffffff0,8);
    assert(seen==unsigned(active));
    std::puts(active ? "TLOU2 GPU IR OK" : "Original GPU IR OK");
}
