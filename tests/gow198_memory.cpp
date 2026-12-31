#include "gow197_memory.h"
#include "gow198_scratch.h"
#include <cassert>
#include <array>
#include <vector>
using namespace Gow197;
struct Ref { int* buffer{}; Bytes offset{},size{}; };
struct Buffer { Bytes SizeBytes() const {return 16*MiB;} Bytes LastTick() const{return 2;} };
struct Entry { Buffer* buffer; Bytes tick,last_used_frame; bool held; };
struct Ring { std::vector<Entry> blocks; unsigned current{}; };
struct Scheduler { bool IsFree(Bytes tick) const {return tick<10;} };
int main() {
    Gow198::Scratch<Ref> s;
    int id{},allocations{};
    constexpr Bytes bytes=Packed(960,540,1,1,1,1,4);
    auto allocate=[&]{return Ref{&id,256+bytes*allocations++,bytes};};
    for (int i=0;i<4;++i) {
        auto r=s.acquire(3,bytes,256,allocate);
        s.finish(3,r.buffer,r.offset);
    }
    assert(allocations==1 && s.saved==6220800 && s.reused==3);
    auto a=s.acquire(3,64,256,allocate);
    auto b=s.acquire(3,bytes,256,allocate);
    assert(a.size==64 && b.offset!=a.offset);
    s.finish(3,a.buffer,a.offset);
    s.finish(4,b.buffer,b.offset);
    assert(!s.ready);
    s.finish(3,b.buffer,b.offset);
    assert(s.acquire(3,bytes,512,allocate).offset!=b.offset);
    s.finish(3,s.slot.buffer,s.slot.offset);
    s.acquire(4,bytes,256,allocate);
    assert(allocations==4);
    s.invalidate();
    assert(!s.ready && !s.slot.buffer);
    Pressure p;
    p.update({},0,1);
    p.update({0,1536*MiB,true},250,2);
    assert(!p.active && !p.below);
    p.update({0,74020*1024,true},500,3);
    assert(p.samples==2 && p.minimum==74020*1024 && p.below==1);
    Buffer buffer;
    Scheduler scheduler;
    std::array<Ring,1> rings{};
    std::array<std::vector<Entry>,1> caches{};
    auto& c=caches[0];
    c.assign(142,{&buffer,2,0,false});
    c[0].held=true;
    c[1].tick=12;
    c[2].last_used_frame=3;
    auto release=[&]{return p.reclaim(rings,caches,scheduler,0,12,16*MiB,8,1000);};
    Bytes t=0;
    assert(p.trimFrame(release,[&]{return t+=250;})==16*MiB);
    assert(p.trimFrame(release,[&]{return t+=100;})==32*MiB);
    assert(c.size()==139 && c[0].held && c[1].tick==12 && c[2].last_used_frame==3);
    p.update({0,384*MiB,true},1100,9);
    assert(p.collectFrame(12) && !p.collectFrame(14) && !p.collectFrame(16));
    assert(p.trimFrame(release,[&]{return t;})==32*MiB);
    p.update({0,1536*MiB,true},1350,10);
    assert(!p.collectFrame(12) && p.collectFrame(13));
    assert(p.trimFrame([&]{return p.reclaim(rings,caches,scheduler,0,12,16*MiB,15,3000);},[&]{return t;})==16*MiB);
    p.update({0,2048*MiB,true},1500,10);
    assert(!p.trimFrame(release,[&]{return t;}));
}
