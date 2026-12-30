// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow168_region.h"
#include "gow137_queue.h"
#include <array>
#include <cassert>
#include <algorithm>
#include <vector>

using Gow168::Op;
constexpr u32 packet(Op op, unsigned payload=1) {
    return 0xc0000000u | (u32(op)<<8) | ((payload-1)<<16);
}
int main() {
    Gow168::Window window;
    assert(!window.Try() && !window.Open(0));
    assert(window.Open(1) && !window.Open(1) && window.Try());
    window.Cool(false);
    for(int i=0;i<15;i++) assert(!window.Try());
    assert(window.Try());
    for(int i=0;i<90;i++) window.EndFrame();
    assert(!window.Try());
    window.Miss();
    assert(window.Try());
    for(int i=0;i<4;i++)window.EndFrame();
    assert(!window.Try());
    assert(window.Open(2));
    for(int i=0;i<96;i++)assert(window.Try());
    assert(!window.Try());
    constexpr auto draw=packet(Op::DrawIndexAuto,2);
    const auto all=[](auto,Op){return true;};
    const auto count=[&](std::span<const u32> p){return Gow168::Scan(p,8,all).draws;};
    for(Op barrier : {Op::WaitRegMem,Op::ReleaseMem,Op::AcquireMem,Op::CondExec,
                      Op::DispatchDirect,Op::IndirectBuffer,Op::DrawIndirect,Op::WriteData}) {
        const u32 w[]={draw,3,0,packet(barrier),0,draw,3,0};
        assert(count(w)==1);
    }
    for(auto head : {draw|1u,draw|2u,packet(Op::Nop,2),packet(Op::DrawIndex2,2),
                     packet(Op::SetShReg,16384),0u,0x40000000u}) {
        const u32 w[]={head,3,0,draw,3,0};
        assert(!count(w));
    }
    for(auto op : {Op::SetShReg,Op::SetConfigReg,Op::SetContextReg,Op::SetUconfigReg}) {
        const u32 w[]={packet(op,2),65535,0,draw,3,0};
        assert(!count(w));
    }
    u32 padded[]={packet(Op::ContextControl,2),0,0,draw,3,0,packet(Op::Nop,3),0,0,0,draw,3,0};
    assert(count(padded)==2);
    padded[9]=1;
    assert(count(padded)==1);
    padded[9]=0;
    padded[7]=0x68750776;
    assert(count(padded)==1);
    const u32 bank[]={packet(Op::SetShReg,3),0x1ff,0,0,draw,3,0};
    assert(!count(bank));
    const u32 short_draw[]={draw,3};
    assert(!count(short_draw));
    std::vector<u32> input;
    for(unsigned i=0;i<18;++i)
        input.insert(input.end(),{0x80000000u,packet(Op::SetContextReg,2),7,i,draw,9,0});
    assert(count(input)==8);
    unsigned reg=0,index=0;
    auto scan=Gow168::Scan(input,4,[&](auto p,Op op){
        if(op==Op::SetContextReg) reg=p[2];
        if(Gow168::Direct(op))assert(reg==index++);
        return true;
    });
    assert(index==4 && scan.words==28);
    auto stop=Gow168::Scan(input,8,[](auto p,Op op){return op!=Op::SetContextReg || p[2]!=2;});
    assert(stop.draws==2);
    std::vector<u32> pad(8192,0x80000000u);
    assert(Gow168::Scan(pad,8,all).words==4096);
    Gow137::Queue q(2,8);
    std::promise<void> release;
    auto gate=release.get_future().share();
    for(int i=0;i<4;i++){
        assert(q.Room168());
        q.Submit([=]{gate.wait();});
    }
    assert(!q.Room168());
    release.set_value();
    q.Drain();
    assert(q.Room168());
    Gow137::Queue none(0,8);
    assert(!none.Room168());
}
