#include "gow200_policy.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
void test_policy(){
    using namespace Gow200;
    Checkpoints p;
    assert(p.Due(true,0,1));
    assert(!p.Due(true,1,2) && !p.Due(true,1,3) && p.Due(true,1,3));
    assert(p.Due(true,1,33) && p.Due(false,1,2));
    static_assert(!Probe(false,true,1,true,5) && !Probe(true,false,1,true,5));
    static_assert(!Probe(true,true,1,false,5) && !Probe(true,true,1,true,250));
    static_assert(!Probe(true,true,2,true,1) && Probe(true,true,1,true,249));
    static_assert(!Local(33,1,20,32) && !Local(33,2,1,32) && !Local(33,1,1,256));
    unsigned history=0,total=0;
    // Four separated 4-page runs. Only the first band is written.
    constexpr std::uint64_t protectedMask=0x000f000f000f000full;
    for(unsigned pass=0;pass<10;++pass){
        const bool fine=Local(history,1,1,16);
        auto dirty=fine?protectedMask&65535:protectedMask;
        assert((dirty&15)==15 && !(dirty&~protectedMask));
        total+=__builtin_popcountll(dirty);
        history=1|((history&31)==1?32:0)|(fine?64:0);
    }
    assert(total==64);
    assert(!Local(history,2,1,16));
    printf("dirty pages %u of 160\n",total);
}
#include "gow200_pages.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <memory>
struct State {std::uint8_t writes,reads;};
constexpr size_t count=1ull<<28;
struct Dense {virtual ~Dense()=default;std::array<State,count> pages{};};
long rss(){
    FILE* f=fopen("/proc/self/smaps_rollup","r");
    assert(f);
    long n=0;
    char line[256];
    while(fgets(line,sizeof(line),f)) if(sscanf(line,"Rss: %ld",&n)==1)break;
    fclose(f);
    return n;
}
int main(){
    test_policy();
    auto dense=std::make_unique<Dense>();
    auto old=rss();
    Gow200::Pages<State,count> sparse;
    auto compare=[&](size_t i){
        auto& a=dense->pages[i];
        auto& b=sparse[i];
        assert(a.writes==b.writes && a.reads==b.reads);
        ++a.reads; ++b.reads; ++a.writes; ++b.writes;
        assert(a.reads==b.reads && a.writes==b.writes);
    };
    compare(0); compare(count-1);
    assert(&sparse[0]+count-1==&sparse[count-1]);
    unsigned long long addr,size;
    size_t n=0;
    while(scanf("%llx %llu",&addr,&size)==2){
        assert(addr+size<=1ull<<40);
        for(size_t i=addr>>12;i<(addr+size+4095)>>12;++i)compare(i);
        ++n;
    }
    auto both=rss();
    dense.reset();
    auto after=rss();
    printf("ranges=%zu denseKiB=%ld sparseKiB=%ld savedKiB=%ld\n",n,both-after,both-old,old-after);
}
