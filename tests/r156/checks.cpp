// SPDX-License-Identifier: GPL-2.0-or-later
#include <bits/stdc++.h>
#include <sys/mman.h>
#include "gow138_wait.h"
#include "gow116_memory.h"
#include "gow197_memory.h"
#include "gow138_ram.h"
#include "gow125_copy.h"
using namespace std;
using namespace AmdGpu;
using u64=unsigned long long;
using u32=unsigned;
using VAddr=u64;
enum class DataSelect {Data64,Data32};
struct PM4CmdReleaseMem {
    u64 addr;
    struct { DataSelect Value()const{return DataSelect::Data64;} } data_sel;
    template<class T> T Address()const{return addr;}
};
struct Pending { u64 address; unsigned num_bytes; u64 before140,position; unsigned source_queue;bool release;bool interrupt140{}; };
struct Host {
    Host* rasterizer=this;
    Gate141 gate141;
    Flow142 flow142;
    Flow143 flow143;
    Release152 release152;
    deque<Pending> pending_fences;
    bool progress{},drained{};
    u64 done=0;
    bool DrawPipeReached(u64 x)const{return done>=x;}
    u64 DrawPipeHead()const{return 64;}
    bool OwnsLabel160(u64,u64,u64)const{return false;}
    bool WaitPrefix160(u64,u64)const{return false;}
    bool TryRelease156(u64 x){if(progress) done=drained?64:x;return DrawPipeReached(x);}
    bool CanQueueLabel(const PM4CmdReleaseMem&)const{return true;}
    bool accept(){
        PM4CmdReleaseMem packet{4096,{}};
        const void* header=&packet;
        bool queued_label=false;
        [[maybe_unused]] bool paired143=false,chained152=false,prefix156=false,gapQueued160=false;
        unsigned vqid=1;
#include "gate.inc"
        return queued_label;
    }
};
static unsigned release(){
    unsigned recovered=0;
    for(unsigned mask=0;mask<64;mask++){
        Host h;
        h.pending_fences.push_back({4096,mask&1?4u:8u,0,16,mask&2?2u:1u,!(mask&4)});
        h.progress=mask&8; h.drained=mask&16;
        if(mask&32) h.pending_fences.push_back({8192,8,24,32,1,true});
        bool ok=h.accept();
        bool expect=h.progress&&!h.drained&&!(mask&7)&&!getenv("GOW156_NO_RELEASE");
        assert(ok==expect);
        if(ok) { ++recovered;assert(h.pending_fences.empty() && h.done<64); }
    }
    Host h;
    h.pending_fences.push_back({4096,8,0,16,1,true});
    assert(!h.release152.Retire156(h.pending_fences,1,4096,8,64,[](auto){return true;},[](auto){return false;}));
    assert(h.pending_fences.size()==1);
    return recovered;
}
using CopyRange=pair<unsigned,unsigned>;
using LockType=mutex;
enum class Type{CPU,GPU};
constexpr size_t TRACKER_BYTES_PER_PAGE=4096;
struct RegionManager {
    mutex lock;
    u64 base{};
    unsigned calls{};
    bitset<64> touched{};
    vector<pair<u64,u64>> written;
    u64 GetCpuAddr(){return base;}
    template<Type t,bool clear>
    void ForEachModifiedRange(u64 at,size_t bytes,auto&& fn){
        static_assert(clear && t==Type::CPU);
        ++calls;
        for(u64 i=(at-base)/4096;i<=(at-base+bytes-1)/4096;++i){
            if(!touched[i])fn(base+i*4096,4096);
            touched.set(i);
        }
    }
    template<Type t,bool set>
    void ChangeRegionState(u64 at,size_t bytes){
        static_assert(t==Type::GPU && set);
        written.emplace_back(at,bytes);
    }
};
struct Tracker {
    RegionManager m[2];
    template<bool create>void IteratePages(u64 at,size_t n,auto&& fn){
        while(n){
            size_t block=64*4096,local=at%block,count=min(n,block-local);
            auto& r=m[at/block];r.base=at-local;fn(&r,local,count);
            at+=count;n-=count;
        }
    }
#include "pages.inc"
};
static unsigned pages(){
    mt19937 rng(156);
    unsigned calls=0;
    for(int pass=0;pass<128;++pass){
        Tracker t;vector<CopyRange> ranges;
        vector<pair<u64,u64>> exact;
        set<u64> expected,got;
        for(unsigned i=0;i<128;++i){
            if(rng()%5==0)continue;
            unsigned a=i*4096+rng()%2000,b=1+rng()%2000;
            ranges.emplace_back(a,b);exact.emplace_back(a,b);expected.insert(i*4096);
        }
        bool upload=false;
        t.ForEachUploadRanges(0,ranges,true,[&](u64 a,u64 n){assert(!upload&&n==4096);assert(got.insert(a).second);},
            [&]{assert(got==expected);upload=true;});
        assert(upload);
        auto gpu=t.m[0].written;
        gpu.insert(gpu.end(),t.m[1].written.begin(),t.m[1].written.end());
        assert(gpu==exact);
        calls+=t.m[0].calls+t.m[1].calls;
    }
    return calls;
}
struct C { u64 srcOffset,dstOffset,size; };
struct Pipeline {
    int srcId=1,dstId=2;
    const int *src=&srcId,*dst=&dstId;
    u64 hazard{};
    int buffer{};
    bool IsBufferAccessed(const int* obj,u64 a,u64 bytes,bool write=false)const{
        assert(write==(obj==dst));return *obj==buffer && hazard>=a && hazard-a<bytes;
    }
    bool conflict(span<const C> copies) {
#include "sparse.inc"
        return needs_flush;
    }
};
static unsigned sparse(){
    unsigned flushed=0;
    for(size_t count:{4,5,8,16,17}){
        vector<C> copies;
        for(size_t j=0;j<count;j++)copies.push_back({j*64,j*128,32});
        for(int side=1;side<=2;side++)for(unsigned k=0;k<count*side*64;k++){
            Pipeline x;x.hazard=k;x.buffer=side;
            bool hit=x.conflict(copies);
            bool real=k%(side*64)<32;
            bool broad=count>4&&(count>16||getenv("GOW156_NO_SPARSE"))&&k<(count-1)*side*64+32;
            assert(hit==(real||broad));
            flushed+=hit;
        }
    }
    return flushed;
}
enum class MemoryType {HostUncached};
constexpr u64 BLOCK_SIZE=16ull<<20,RING_IDLE_FRAMES=3000,LARGE_IDLE_FRAMES=3000;
struct StagingBufferPool {
    struct Buffer {u64 tick;u64 LastTick()const{return tick;}u64 SizeBytes()const{return 32ull<<20;}};
    struct Block {Buffer* buffer;u64 last_used_frame;};
    struct Ring {vector<Block> blocks;size_t current{};};
    struct LargeBuffer {Buffer* buffer;u64 tick,last_used_frame;bool held;};
    array<Ring,3> rings{};
    array<vector<LargeBuffer>,3> large_caches{};
    struct {bool IsFree(u64 tick){return tick<10;}} scheduler;
    u64 frame{},trimmed{},cold_reuses146{},accelerated156{},keep_blocks=32;
    Gow197::Pressure pressure197;
    unsigned highSamples156{};
    bool reclaim138{},pressure156{};
    void TrimPressure155(u64){abort();}
    void PublishStats(){}
    void TickFrame();
    void TrimRing(Ring&,bool);
    void TrimLarge(vector<LargeBuffer>&,bool);
};
#include "cache.inc"
static u64 pressure(){
    StagingBufferPool p;
    p.pressure197.next=~u64{0}; // Isolate the original GPU-only policy.
    StagingBufferPool::Buffer ready{1},busy{40};
    auto& ring=p.rings[0];auto& cache=p.large_caches[0];
    ring.blocks.assign(39,{&ready,0});
    ring.current=3;ring.blocks[1].buffer=&busy;
    cache.assign(45,{&ready,1,0,false});
    cache[0].held=true;cache[1].tick=44;cache[2].last_used_frame=170;
    for(int i=0;i<320;++i){
        if(i<=170)cache[2].last_used_frame=i;
        auto prev=p.trimmed;p.TickFrame();
        assert(p.trimmed-prev<=48ull<<20);
        assert(cache[0].held&&cache[1].tick==44&&cache[2].last_used_frame==u64(min(i,170)));
        assert(ring.blocks[1].buffer==&busy&&ring.current<ring.blocks.size());
        if(i<159)assert(!p.trimmed);
    }
    assert(p.trimmed==(getenv("GOW156_NO_PRESSURE")?96ull:368ull)<<20);
    return p.trimmed>>20;
}
int main(){
    cout<<"prefix="<<release()<<" trackerCalls="<<pages()<<" barriers="<<sparse()<<" retiredMiB="<<pressure()<<endl;
}
