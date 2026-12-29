// SPDX-License-Identifier: GPL-2.0-or-later
#include <sys/mman.h>
#include "common/bit_array.h"
#include "video_core/gow140_trace.h"
#include "gow3_copy.h"

namespace Gow3Toggle {constexpr auto ParallelCopies=PendingFenceWaits;}
static int mode153;
#include "pool.inc"
template<class T,size_t N> struct InlineGroup{
    T items[N]; size_t n=0;
    void push_back(T t){assert(n<N);items[n++]=t;}
    auto begin(){return items;}
    auto end(){return items+n;}
    bool empty(){return !n;}
};
using Bits153=Common::BitArray<1024>;
static Bits153 expand153(size_t start_page, Bits153 writeable, Bits153 gpu,
                         u8& prior, bool sparse153, u8* bands154=nullptr){
    using RegionBits=Bits153;
    bool narrow154=bands154 && (mode153&128);
    auto* prior153=&prior;
    Bits153 cpu=writeable;
    cpu.Set(start_page);
    size_t first=0,end=256,end_page=start_page+1;
#include "expand.inc"
    return cpu;
}
namespace Gow3Stats {
#include "timer.inc"
}
struct Stream153 {
    struct Span{u64 srcOffset,dstOffset,size;};
    struct Memory{
        void CopySparseSerial(VAddr src,u8* dest,u64 n){memcpy(dest,(void*)src,n);}
#include "sparse.inc"
    } manager,*memory=&manager;
    struct FakeBuffer {bool is_coherent=true;} buf;
    struct Instance {u64 NonCoherentAtomSize(){return 256;}} instance;
    struct Stage{
        u8* mapped; u64 offset=0;
        FakeBuffer* buffer;
        void Flush() const {} // coherent host memory
    };
    struct Arena{u64 cpu_addr=0;} backing,*arena=&backing;
    static void RunGuestCopy(const Gow3Copy::Item& item){
        static_cast<Stream153*>(item.context)->memory->CopySparseMemory(
            item.source,(u8*)item.destination,item.size);
    }
    void* upload(span<Span> copies,u64 total_size_bytes,Stage staging){
    {
#include "upload.inc"
        abort();
    }
    vector<Gow3Copy::Item> guest_batch;
    u64 guest_bytes=0,host_copies_issued=0;
    atomic<u64> host_copies_done{};
    bool deferred=false;
    bool HasDeferredSignals()const{return deferred;}
#include "tail.inc"
    void KickRecording(bool force){assert(force);host_copies_done=host_copies_issued;}
#include "join.inc"
    u64 fenceNs{},fenceBytes{};
    static constexpr size_t cap=52_MB,small=48_MB;
    u8 *src=nullptr,*dst=nullptr;
    int profile{};
    u64 waited{},protectedNs{},calls{},faults{},bytes{},pages{},ready{},signals{};
    u64 start154{},untilJoin{},untilSignal{},untilReturn{};
    array<u8,8> prior{},bands{};
    void protect(size_t pos,size_t n,int perm){
        assert(pos+n<=cap && !mprotect(src+pos,n,perm));
        ++calls;pages+=n/4096;
    }
    void init(){
        assert(sysconf(_SC_PAGESIZE)==4096);
        for(auto ptr:{&src,&dst}){
            *ptr=(u8*)mmap(nullptr,cap,PROT_READ|PROT_WRITE,MAP_ANONYMOUS|MAP_PRIVATE,-1,0);
            assert(*ptr!=MAP_FAILED);
            madvise(*ptr,cap,MADV_NOHUGEPAGE);
        }
        mt19937 gen(153);
        for(size_t i=0;i<cap;i+=sizeof(u32)){
            u32 x=gen();memcpy(src+i,&x,sizeof x);
        }
        memset(dst,0,cap);
    }
    void reset(int p,int m){
        assert(Gow3Copy::Idle()&&guest_batch.empty());
        profile=p;mode153=m;
        assert(Gow3Copy::Idle());
        untilJoin=untilSignal=untilReturn=fenceNs=fenceBytes=0;
        Gow140::middle154=0;
        Gow140::busy154=0;
        Gow140::fine154=Gow140::backoff154=0;
        protect(0,cap,PROT_READ|PROT_WRITE);
        // The middle half is already writable and not rebound. The first
        // and last quarter have existing clean, protected backing.
        memcpy(dst+40_MB,src+40_MB,8_MB);
        memset(dst,0,40_MB);
        memset(dst+small,0,16_KB);
        if(profile>=6)memset(dst+40_MB,0,4_MB);
        else for(int j=0;j<8;++j){
            auto at=40_MB+j*1_MB;
            protect(at,256_KB,PROT_READ);
            protect(at+768_KB,256_KB,PROT_READ);
            Bits153 writable;writable.SetRange(64,192);
            prior[j]=bands[j]=0;
            for(int k=0;k<2;++k)expand153(0,writable,{},prior[j],true,&bands[j]);
            if(profile==4)expand153(192,writable,{},prior[j],true,&bands[j]);
        }
        waited=protectedNs=calls=faults=bytes=pages=ready=signals=0;
        Gow140::split153=Gow140::windows153=Gow140::tails153=0;
    }
    void islands(){
        for(int j=0;j<8;++j){
            const auto at=40_MB+j*1_MB;
            Bits153 writable;writable.SetRange(64,192);
            auto begin=Gow140::Now();
            auto mask=expand153(0,writable,{},prior[j],mode153&16,&bands[j]);
            ++faults;
            // A writable gap permits a single spanning unprotect.
            protect(at,mask.Get(192)?1_MB:(mask.Get(16)?256_KB:64_KB),PROT_READ|PROT_WRITE);
            src[at]^=1;
            if(profile==2 || profile==4){
                if(!mask.Get(192)){
                    ++faults;
                    const bool suffix=!mask.Get(16);
                    mask=expand153(192,mask,{},prior[j],mode153&16,&bands[j]);
                    // A fine first range can leave a protected suffix in word zero.
                    assert(mask.Get(16));
                    protect(at+(suffix?64_KB:768_KB),suffix?960_KB:256_KB,PROT_READ|PROT_WRITE);
                }
                src[at+768_KB]^=2;
            }
            for(auto off:{0_KB,768_KB}){
                if(!mask.Get(off/4096))continue;
                protect(at+off,mask.Get(16)?256_KB:64_KB,PROT_READ);
            }
            protectedNs+=Gow140::Now()-begin;
            for(auto off:{0_KB,768_KB}){
                if(!mask.Get(off/4096))continue;
                auto n=mask.Get(16)?256_KB:64_KB;
                Gow3Copy::QueueCopy({RunGuestCopy,this,(u64)src+at+off,
                                    (u64)dst+at+off,n,0});
                bytes+=n;
            }
        }
        Gow3Copy::FlushBatch();
    }
    void block(u64 pos,u64 n){
        Span c{0,(u64)src+pos,n};
        upload({&c,1},n,{dst+pos,0,&buf});
        assert(c.dstOffset==(u64)src+pos && c.srcOffset==0 && c.size==n);
        bytes+=n;
    }
    void issue(unsigned i){
        if(profile==8){
            start154=Gow140::Now();
            block(i*1_MB,1_MB);
            return;
        }
        if(profile>=6){
            if(i<(profile==6?6u:10u)){
                start154=Gow140::Now();
                block(i*4_MB,profile==6 && i==5?3_MB:4_MB);
            }
            return;
        }
        if(profile==1||profile==5){
            if(i==0||i==5)start154=Gow140::Now();
        }else if(i<6)start154=Gow140::Now();
        if(profile==5){
            if(i==0 || i==5){
                Span spans[5];
                for(int k=0;k<5;++k)spans[k]={k*4_MB,(u64)src+(i+k)*4_MB,4_MB};
                upload(spans,20_MB,{dst+i*4_MB,0,&buf});
                bytes+=20_MB;
            }
            if(i==5)islands();
        }else if(profile==3){
            if(i<6)for(int j=0;j<4;++j)block(i*4_MB+j*1_MB,1_MB);
        }else{
            if(i<(profile==1?10u:5u))block(i*4_MB,4_MB);
            if(i==5)islands();
        }
    }
    void consume(unsigned i){
        if(profile==8){
            Gow3Copy::AfterCopies([this]{untilSignal+=Gow140::Now()-start154;++signals;});
            auto t=Gow140::Now();
            Gow3Copy::WaitAsync();
            auto end=Gow140::Now();
            untilJoin+=t-start154;
            waited+=end-t;
            untilReturn+=end-start154;
            return;
        }
        // Synthetic sensitivity to synchronous tails. For the same 150
        // joins, vary the number of medium leftovers. The size distribution
        // is a test parameter, not an observation of the guest.
        if(profile>=6){
            if(i<(profile==6?6u:10u)){
                Gow3Copy::AfterCopies([this]{untilSignal+=Gow140::Now()-start154;++signals;});
                auto t=Gow140::Now();
                Gow3Copy::WaitAsync();
                auto end=Gow140::Now();
                untilJoin+=t-start154;
                waited+=end-t;
                untilReturn+=end-start154;
            }
            const unsigned jobs=profile==6?8:32;
            auto begin=Gow140::Now();
            for(unsigned k=i*10;k<i*10+10;++k){
                if(k*jobs/150!=(k+1)*jobs/150){
                    const auto at=(profile==6?23_MB:40_MB)+fenceBytes;
                    guest_batch.push_back({RunGuestCopy,this,(u64)src+at,(u64)dst+at,128_KB,0});
                    guest_bytes=128_KB;
                    fenceBytes+=guest_bytes;
                    bytes+=guest_bytes;
                }
                if(mode153&256)NewJoin();else OldJoin();
                assert(!guest_bytes && guest_batch.empty());
            }
            fenceNs+=Gow140::Now()-begin;
            return;
        }
        // Profiles 0/2 have short dependencies. 1 submits two longer
        // bursts. 3 uses only 1 MiB blocks without any new fast paths.
        if(((profile==1||profile==5)?(i==4||i==9):i<6)){
            Gow3Copy::AfterCopies([this]{untilSignal+=Gow140::Now()-start154;++signals;});
            auto t=Gow140::Now();
            Gow3Copy::WaitAsync();
            auto end=Gow140::Now();
            waited+=end-t;
            untilJoin+=t-start154;
            untilReturn+=end-start154;
        }
        if(i>=13 && profile!=3){
            const auto at=small+(i-13)*8_KB;
            guest_batch.push_back({RunGuestCopy,this,(u64)src+at,(u64)dst+at,8_KB,0});
            guest_bytes=8_KB;
            auto t=Gow140::Now();
            FlushSubmit153();
            Gow3Copy::FlushBatch();
            Gow3Copy::WaitAsync();
            ready+=Gow140::Now()-t;
        }
    }
    void verify(){
        if(profile==8 || profile==3){
            if((mode153&64) && profile==3)assert(Gow140::busy154>=6_MB && Gow140::busy154<=bytes);
            else assert(Gow140::busy154==((mode153&64)?bytes:0));
            if(profile==8){
                assert(signals==15 && Gow3Copy::Idle() && bytes==15_MB);
                assert(!memcmp(dst,src,bytes));
                return;
            }
        }
        if(profile>=6){
            const auto total=profile==6?24_MB:44_MB;
            assert(Gow3Copy::Idle() && signals==(profile==6?6:10));
            assert(bytes==total && !memcmp(dst,src,total));
            assert(fenceBytes==(profile==6?1_MB:4_MB));
            assert(Gow140::middle154==((mode153&256)?fenceBytes:0));
            return;
        }
        assert(signals==((profile==1||profile==5)?2:6) && Gow3Copy::Idle());
        const auto n=(profile==1||profile==5)?40_MB:profile==3?24_MB:20_MB;
        assert(!memcmp(dst,src,n));
        assert(!memcmp(dst+40_MB,src+40_MB,8_MB));
        if(profile!=3)assert(!memcmp(dst+small,src+small,16_KB));
        if((mode153&8) && profile!=3 && profile!=5){
            assert(Gow140::split153>=1 && Gow140::split153<=n/4_MB);
        }else assert(!Gow140::split153);
        if(profile==5)assert(Gow140::busy154==((mode153&64)?40_MB:0));
        assert(Gow140::fine154==((mode153&128)&&(profile<3||profile==5)?8:0));
        assert(Gow140::backoff154==((mode153&128)&&profile==2?8:0));
        assert(Gow140::tails153==((mode153&32)&&profile!=3?2:0));
        assert(Gow140::windows153==((mode153&16)&&(profile<3||profile==5)?8:0));
    }
} stream153;
static u64 process153(){
    timespec t;assert(!clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t));
    return t.tv_sec*1000000000ull+t.tv_nsec;
}
#include "guards.inc"
