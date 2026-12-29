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
                         u8& prior, bool sparse153){
    auto* prior153=&prior;
    Bits153 cpu=writeable;
    cpu.Set(start_page);
    size_t first=0,end=256,end_page=start_page+1;
#include "expand.inc"
    return cpu;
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
    static constexpr size_t cap=52_MB,small=48_MB;
    u8 *src=nullptr,*dst=nullptr;
    int profile{};
    u64 waited{},protectedNs{},calls{},faults{},bytes{},pages{},ready{},signals{};
    array<u8,8> prior{};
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
        protect(0,cap,PROT_READ|PROT_WRITE);
        // The middle half is already writable and not rebound. The first
        // and last quarter have existing clean, protected backing.
        memcpy(dst+40_MB,src+40_MB,8_MB);
        memset(dst,0,40_MB);
        memset(dst+small,0,16_KB);
        for(int j=0;j<8;++j){
            auto at=40_MB+j*1_MB;
            protect(at,256_KB,PROT_READ);
            protect(at+768_KB,256_KB,PROT_READ);
            Bits153 writable;writable.SetRange(64,192);
            prior[j]=0;
            expand153(0,writable,{},prior[j],true); // same previous fault
            if(profile==4)expand153(192,writable,{},prior[j],true);
        }
        waited=protectedNs=calls=faults=bytes=pages=ready=signals=0;
        Gow140::split153=Gow140::windows153=Gow140::tails153=0;
    }
    void islands(){
        for(int j=0;j<8;++j){
            const auto at=40_MB+j*1_MB;
            Bits153 writable;writable.SetRange(64,192);
            auto begin=Gow140::Now();
            auto mask=expand153(0,writable,{},prior[j],mode153&16);
            ++faults;
            // A writable gap permits a single spanning unprotect.
            protect(at,mask.Get(192)?1_MB:256_KB,PROT_READ|PROT_WRITE);
            src[at]^=1;
            if(profile==2 || profile==4){
                if(!mask.Get(192)){
                    ++faults;
                    mask=expand153(192,mask,{},prior[j],mode153&16);
                    protect(at+768_KB,256_KB,PROT_READ|PROT_WRITE);
                }
                src[at+768_KB]^=2;
            }
            for(auto off:{0_KB,768_KB}){
                if(!mask.Get(off/4096))continue;
                protect(at+off,256_KB,PROT_READ);
            }
            protectedNs+=Gow140::Now()-begin;
            for(auto off:{0_KB,768_KB}){
                if(!mask.Get(off/4096))continue;
                Gow3Copy::QueueCopy({RunGuestCopy,this,(u64)src+at+off,
                                    (u64)dst+at+off,256_KB,0});
                bytes+=256_KB;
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
        if(profile==3){
            if(i<6)for(int j=0;j<4;++j)block(i*4_MB+j*1_MB,1_MB);
        }else{
            if(i<(profile==1?10u:5u))block(i*4_MB,4_MB);
            if(i==5)islands();
        }
    }
    void consume(unsigned i){
        // Profiles 0/2 have short dependencies. 1 submits two longer
        // bursts. 3 uses only 1 MiB blocks without any new fast paths.
        if((profile==1?(i==4||i==9):i<6)){
            Gow3Copy::AfterCopies([this]{++signals;});
            auto t=Gow140::Now();
            Gow3Copy::WaitAsync();
            waited+=Gow140::Now()-t;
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
        assert(signals==(profile==1?2:6) && Gow3Copy::Idle());
        const auto n=profile==1?40_MB:profile==3?24_MB:20_MB;
        assert(!memcmp(dst,src,n));
        assert(!memcmp(dst+40_MB,src+40_MB,8_MB));
        if(profile!=3)assert(!memcmp(dst+small,src+small,16_KB));
        if((mode153&8) && profile!=3){
            assert(Gow140::split153>=1 && Gow140::split153<=n/4_MB);
        }else assert(!Gow140::split153);
        assert(Gow140::tails153==((mode153&32)&&profile!=3?2:0));
        assert(Gow140::windows153==((mode153&16)&&profile<3?8:0));
    }
} stream153;
static u64 process153(){
    timespec t;assert(!clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t));
    return t.tv_sec*1000000000ull+t.tv_nsec;
}
#include "guards.inc"
