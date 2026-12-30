// SPDX-License-Identifier: GPL-2.0-or-later
#include "host.inc"
#include "pipe.inc"
#include "common/bit_array.h"
#include "video_core/renderer_vulkan/vk_barrier_tracker.h"
using namespace AmdGpu;
enum class PM4Predicate {PredDisable,PredEnable};
template<class T> struct Field { T v{}; T Value()const{return v;} };
#define UNREACHABLE() abort()
struct PM4CmdWaitRegMem {
#include "op.inc"
    Field<Engine> engine;
    Field<MemSpace> mem_space{MemSpace::Memory};
    Field<Function> function{Function::GreaterThanEqual};
    struct { Field<PM4Predicate> predicate; } header;
    Field<unsigned> swap;
    u32 mask=255, ref=20;
    u64 addr=4096;
    template<class T>T Address()const{return addr;}
#include "test.inc"
};
struct Fence {
    u64 address=4096, data=42, position=16, before140=0;
    unsigned num_bytes=8, source_queue=1;
    bool release=true,interrupt140=false;
};
#include "forward.inc"
struct Rasterizer {
    struct PendingWrite {VAddr begin,end;u64 position;};
    vector<PendingWrite> pending_writes{{4096,4104,16}};
    bool ready=true, independent=true;
    u64 head=32, done=16;
    bool PrefixReady145()const{return ready;}
    bool IndependentPoll142(u64){return independent;}
    bool TryPrefix140(u64 p){return p<=done;}
    u64 DrawPipeHead()const{return head;}
    bool OwnsLabel160(VAddr,u64,u64)const;
    bool WaitPrefix160(VAddr,u64);
};
#include "guard.inc"
static void labels(){
    for(unsigned mask=0;mask<1024;++mask){
        deque<Fence> q(1);auto& f=q.front();Rasterizer r;Release152 rel;Flow143 guard;
        if(mask&1) f.interrupt140=true;
        if(mask&2) f.release=false;
        if(mask&4) f.num_bytes=4;
        if(mask&8) f.source_queue=2;
        if(mask&16) guard.end=20;
        if(mask&32) r.pending_writes[0].position=17;
        if(mask&64) r.ready=false;
        if(mask&128) f.address=4104;
        if(mask&256) f.position=32;
        if(mask&512) q.push_back(Fence{});
        bool ok=rel.Gap160(q,1,4096,8,32,guard,[&](auto a,auto n,auto t){return r.OwnsLabel160(a,n,t);});
        assert(ok==!mask);
    }
    Rasterizer r;
    assert(r.WaitPrefix160(4096,16));
    assert(!r.WaitPrefix160(4097,16)&&!r.WaitPrefix160(4096,17));
    r.done=15;assert(!r.WaitPrefix160(4096,16));
    r.done=16;r.independent=false;assert(!r.WaitPrefix160(4096,16));
    for(unsigned flags=0;flags<1024;++flags){
        PM4CmdWaitRegMem w;Fence f;
        if(flags&1)w.mask=3;
        if(flags&2)w.addr+=2;
        if(flags&4)w.ref=43;
        if(flags&8)w.header.predicate.v=PM4Predicate::PredEnable;
        if(flags&16)w.swap.v=1;
        if(flags&32)f.interrupt140=true;
        if(flags&64)f.source_queue=2;
        if(flags&128)f.position=19;
        if(flags&256)f.release=false;
        if(flags&512)w.function.v=PM4CmdWaitRegMem::Function::LessThan;
        assert(ForwardRelease86(w,f,1,16)==!flags);
    }
    PM4CmdWaitRegMem w;Fence f;w.addr+=4;f.data=23ull<<32;
    assert(ForwardRelease86(w,f,1,16));
    w.function.v=PM4CmdWaitRegMem::Function::Equal;w.ref=23;f.interrupt140=true;
    assert(ForwardRelease86(w,f,1,16));
}
namespace vk {enum AccessFlagBits2{eIndirectCommandRead=1,eTransferRead=2};}
namespace Gow3Toggle {enum Flag{CoarseReadTracking};bool Disabled(Flag){return false;}}
static void exact(){
    using namespace Vulkan;
    for(u64 size:{4,12,16,20,256,257})for(int src_access:{1,2,4}){
        AddressRange range{1,4096,4096+size-1};const unsigned WRITE_MASK=8;
#include "exact.inc"
        BarrierTracker tracker;
        tracker.InsertRange(range,Access::Read);
        assert(tracker.FindRange({1,4096+size-1,4096+size+3},Access::Read));
        assert(tracker.FindRange({1,4096+size,4096+size+3},Access::Read)==(size>256||src_access==4));
    }
    // One true write-after-read per four requests. All four writes
    // share the same page as the corresponding indirect arguments.
    BarrierTracker coarse, precise;
    unsigned broad=0, exactHits=0;
    for(unsigned i=0;i<64;++i) {
        int src_access=i%2?1:2;
        const u64 size=i%2?12:4,offset=4096ull*(i+1);
        const unsigned WRITE_MASK=8;
        AddressRange range{1,offset,offset+size-1};
#include "exact.inc"
        precise.InsertRange(range,Access::Read);
        coarse.InsertRange({1,offset,offset+4095},Access::Read);
        const u64 at=offset+(i%4?64:0);
        const AddressRange write{1,at,at+3};
        broad+=coarse.FindRange(write,Access::Read);
        const bool conflict=precise.FindRange(write,Access::Read);
        assert(conflict==(i%4==0));
        exactHits+=conflict;
    }
    assert(broad==64 && exactHits==16);
}
enum class MemoryType {HostUncached,DeviceLocal,Other};
namespace Gow197 {bool compact=false; bool Compact(){return compact;}}
namespace Gow118 {bool enabled(){return true;}atomic<bool> trim{};}
struct Buffer {u64 size;u64 SizeBytes()const{return size;}};
struct LargeBuffer{Buffer* buffer;u64 last_used_frame,tick;bool held;};
constexpr u64 MiB=1<<20,BLOCK_SIZE=16*MiB;
u64 RoundAllocationSize(u64 n){return n;}
LargeBuffer* choose(vector<LargeBuffer>& cache,bool pressure156=true,bool deferred=false,
                    MemoryType type=MemoryType::HostUncached,bool low=false){
    struct {bool active;} pressure197{low};
    const u64 size=32*MiB,frame=500;bool reclaim138=true;
    struct {bool IsFree(u64 t){return t<10;}} scheduler;
#include "borrow.inc"
    return best;
}
void staging(){
    Buffer cold{64*MiB},small{36*MiB},huge{65*MiB};
    vector<LargeBuffer> c{{&cold,0,2,true},{&cold,490,1,false},{&cold,0,11,false},{&huge,0,1,false}};
    assert(!choose(c));
    assert(choose(c,false,false,MemoryType::HostUncached,true)==&c[1]);
    assert(!choose(c,false,true,MemoryType::HostUncached,true));
    Gow197::compact=true;
    assert(choose(c,false,false,MemoryType::DeviceLocal)==&c[1]);
    assert(!choose(c,false,true,MemoryType::DeviceLocal));
    Gow197::compact=false;
    c.push_back({&cold,0,9,false});
    assert(choose(c)==&c.back()&&!choose(c,false)&&!choose(c,true,true)&&!choose(c,true,false,MemoryType::Other));
    c.push_back({&small,499,2,false});
    assert(choose(c)==&c.back());
}
#define RENDERER_TRACE ((void)0)
struct PageState {
    unsigned num_read_watchers, writes;
    unsigned Perms()const{return num_read_watchers?0:writes?1:2;}
    template<int delta,bool read> u8 AddDelta(){auto& n=read?num_read_watchers:writes;n+=delta;return n;}
    bool operator==(const PageState&)const=default;
};
template<unsigned Bits>struct Pages {
    static constexpr unsigned PM_PAGE_BITS=Bits, PM_PAGE_SIZE=1u<<Bits;
    array<PageState,1024> cached_pages{};
    vector<tuple<u64,u64,unsigned>> calls;
    void Protect(u64 a,u64 b,unsigned p){calls.emplace_back(a,b,p);}
    template<bool track,bool is_read> void update(Common::BitArray<1024>& mask,bool skip){
        const auto start_range=mask.FirstRange(),end_range=mask.LastRange();
        size_t base_page=0;
#include "pages.inc"
    }
};
template<bool track,bool read>void pages(){
    mt19937 rng(728);
    for(unsigned n=0;n<300;++n){
        Pages<12> a;
        Common::BitArray<1024> mask{};
        for(unsigned i=0;i<1024;++i){
            a.cached_pages[i]={unsigned(rng()%3u),unsigned(rng()%3u)};
            if(i==0||i==1023||rng()%100<(n%12)){
                mask.SetRange(i,i+1);
                if(!track) a.cached_pages[i]={1,1};
            }
        }
        Pages<14> c;
        c.cached_pages=a.cached_pages;
        auto d=c;
        c.update<track,read>(mask,false);
        d.update<track,read>(mask,true);
        assert(c.cached_pages==d.cached_pages && c.calls==d.calls);
        auto b=a;
        a.update<track,read>(mask,false);
        b.update<track,read>(mask,true);
        assert(a.cached_pages==b.cached_pages && a.calls==b.calls);
    }
}
static u64 work(u64 x,unsigned count){
    while(count--) x=(x^(x>>13))*0x9e3779b185ebca87ull;
    return x;
}
struct Replay {
    struct Job{u64 seq;unsigned cost;};
    u64 done{},hash{},id{},producer{};
    static void consume(void* ctx,const u8* ptr,u32 n){
        Replay& r=*static_cast<Replay*>(ctx);
        Job j;assert(n==sizeof j);memcpy(&j,ptr,n);
        assert(j.seq==++r.done);
        r.hash^=work(j.seq,j.cost);
    }
    Vulkan::DrawPipe pipe{consume,this};
    void send(unsigned cost){
        Job j{++id,cost};memcpy(pipe.Begin(sizeof j),&j,sizeof j);pipe.Commit(sizeof j);
    }
    // Fixed FIFO workload. Only the dependency choices vary. Every mode
    // drains the tail and compares both producer and consumer results.
    void run(unsigned mode){
        deque<Fence> q(1);auto& f=q.front();
        Flow143 guard;
        Release152 rel;
        Rasterizer r;
        PM4CmdWaitRegMem wait;
        unsigned hits=0;
        for(unsigned n=0;n<96;n++){
            f.before140=pipe.Head();send(240);
            f.position=pipe.Head();r.pending_writes[0].position=f.position;
            bool skip=false;
            if(n%16==0){
                send(6200);
                if(mode&1)skip=rel.Gap160(q,1,4096,8,pipe.Head(),guard,
                    [&](auto a,auto bytes,auto pos){return r.OwnsLabel160(a,bytes,pos);});
                // Credit the baseline with a successful R156 prefix wait.
                if(!skip)while(!pipe.TryPrefix140(f.position)) COMMON_CPU_RELAX();
                send(180);
            }else if(n%8==1){
                skip=(mode&2) && ForwardRelease86(wait,f,1,pipe.Head()) &&
                    r.OwnsLabel160(4096,8,f.position);
                if(!skip)pipe.Drain(2,false,6);
            }else if(n%8==2){
                send(6800);
                if(mode&4){
                    r.head=pipe.Head();r.done=f.position;
                    skip=pipe.TryPrefix140(f.position) && r.WaitPrefix160(4096,f.position);
                }
                if(!skip)pipe.Drain(2,false,6);
            }else pipe.Drain(2,false,6);
            hits+=skip;
            producer^=work(id,1200);
        }
        pipe.Drain(2,false,6);
        assert(id==done && hits<=30);
    }
};
static u64 processTime(){
    timespec t{};
    assert(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t)==0);
    return t.tv_sec*1000000000ull+t.tv_nsec;
}
int main(int argc,char**){
    labels();exact();staging();
    pages<true,true>();pages<false,true>();pages<true,false>();pages<false,false>();
    if(argc<2)return 0;
    pin(6);Replay r;mt19937 rng(17);
    for(int run=-3;run<25;run++){
        array<unsigned,6> modes{0,1,2,4,6,7};shuffle(modes.begin(),modes.end(),rng);
        u64 expected=0;
        for(auto m:modes){
            r.done=r.id=r.hash=r.producer=0;
            auto cpuStart=processTime(),start=Common::FencedRDTSC();
            for(int i=0;i<12;++i)r.run(m);
            auto elapsed=Common::FencedRDTSC()-start;
            if(!expected)expected=r.hash^r.producer;
            assert(expected && expected==(r.hash^r.producer));
            if(run>=0)cout<<run<<','<<m<<','<<elapsed/12e6<<','<<(processTime()-cpuStart)/12e6<<'\n';
        }
    }
}
