// SPDX-License-Identifier: GPL-2.0-or-later
#include "host.h"
#include "candidate.inc"
#include "counts.inc"
using namespace AmdGpu;
using VAddr=u64;
enum class PM4ItOpcode{WaitRegMem=2};
enum class PM4Predicate{PredDisable,PredEnable};
template<class T>struct Val{T v{};T Value()const{return v;}};
#define UNREACHABLE() abort()
struct PM4CmdWaitRegMem{
#include "op.inc"
    Val<Engine> engine;
    Val<MemSpace> mem_space{MemSpace::Memory};
    Val<Function> function;
    struct{Val<PM4Predicate> predicate;}header;
    Val<unsigned> swap;
    unsigned mask=255,ref=10,word=10;
    bool forbidden=false;
    template<class T>T Address()const{return 16384;}
    bool Test(int)const{assert(!forbidden);return TestValue(word);}
#include "test.inc"
};
namespace Gow3Toggle{enum Flag{PendingFenceWaits};bool Disabled(Flag){return false;}}
#define YIELD_ASC(vqid) co_await std::suspend_always{}
struct Pending {bool release;unsigned source_queue;u64 address;unsigned num_bytes;u64 position;bool interrupt140;u64 before140;};
static u64 mix(u64 x,int count){
    while(count--) x=(x^(x>>13))*0x9e3779b185ebca87ULL;
    return x;
}
#ifdef TEST_RELEASE152
#include "release.h"
#endif
#ifdef TEST_STREAM153
#include "stream.h"
#endif
struct Replay:Schedule{
#ifdef TEST_RELEASE152
#include "batch.inc"
#endif
    u64 seq{},done{},hash{},producer{},stamp{};
    static void consume(void* ptr,const u8* data,u32 bytes){
        auto& s=*static_cast<Replay*>(ptr);
#ifdef TEST_RELEASE152
        if(bytes==sizeof(Label152)){
            Label152 label;memcpy(&label,data,bytes);s.write(label);return;
        }
#endif
        u64 n;assert(bytes==sizeof(n));memcpy(&n,data,bytes);
        assert(n==++s.done);
        s.hash^=mix(n,30000);
        s.stamp=cpu();
    }
    Vulkan::DrawPipe pipe{consume,this};
    Replay* rasterizer=this;
    struct{int reg_array{};}regs;
    deque<Pending> pending_fences;
    Flow142 flow142{};
    bool gapQueued160{};
    Flow143 flow143{};
    PM4CmdWaitRegMem cmd;
    bool labels=true,finished=false,requested=false,busy=false,dependent=false;
    unsigned vqid=1,mode{},answer{},cases{},scenario{};
    bool DrawPipeIdle(){
#ifdef TEST_RETRY225
        if(forceTail)return false;
#endif
        bool idle=pipe.Idle();
        if(idle)cmd.forbidden=false;
        return idle;
    }
    u64 DrawPipeHead(){return pipe.Head();}
    bool DrawPipeReached(u64 p){return pipe.Reached(p);}
    void DrainDrawPipe(u32 why){
#ifdef TEST_RETRY225
        if(forceTail)++forcedDrains;
        forceTail=false;
#endif
        pipe.Drain(why,false,6);cmd.forbidden=false;
    }
    bool OwnsLabel160(u64,u64,u64)const{return false;}
    bool WaitPrefix160(u64,u64)const{return false;}
    bool IndependentPoll142(u64 addr){return !dependent && addr==16384;}
    bool PrefixReady145(){return false;}
    bool TryPrefix140(u64 pos){return pipe.TryPrefix140(pos);}
    bool TryRelease156(u64 pos){return pipe.TryPrefix140(pos);}
    bool PendingFenceValue(u64,u32&){return false;}
    bool ForwardRelease86(const PM4CmdWaitRegMem&,Pending,unsigned,u64){return false;}
    void push(){
        ++seq;memcpy(pipe.Begin(sizeof seq),&seq,sizeof seq);pipe.Commit(sizeof seq);
    }
#ifdef TEST_RETRY225
    bool forceTail{};
    unsigned forcedDrains{};
#endif
    Task peer(){
        while(!finished){
            if(requested){
                requested=false;
                if(!busy)push();
#ifdef TEST_RETRY225
                if(scenario>=6) {
                    forceTail=true;
                    co_await suspend_always{};
                    if(scenario==7)dependent=true;
                }
#endif
                producer^=mix(seq,4500);
                if(scenario==1)dependent=true; // the peer has queued an overlapping write
                cmd.word=answer;
                cmd.forbidden=dependent;
            }
            co_await suspend_always{};
        }
    }
    Task frame(unsigned safe,unsigned count,unsigned initial){
        for(unsigned i=0;i<count;++i){
#ifdef TEST_RELEASE152
            if (!scenario && i<conflicts) batch(i);
#endif
#ifdef TEST_STREAM153
            if (!scenario) stream153.issue(i);
#endif
            busy=i<initial;
            dependent=i>=safe;
            cmd.header.predicate.v=scenario==2?PM4Predicate::PredEnable:PM4Predicate::PredDisable;
            cmd.swap.v=scenario==3;
            cmd.mem_space.v=scenario==4?PM4CmdWaitRegMem::MemSpace::Register:PM4CmdWaitRegMem::MemSpace::Memory;
            labels=scenario!=5;
            cmd.function.v=static_cast<PM4CmdWaitRegMem::Function>(array{1,2,4,5,6}[i%5]);
            cmd.word=array{10u,11u,10u,9u,10u}[i%5];
            answer=256+array{9u,10u,11u,10u,11u}[i%5];
            assert(!cmd.Test(0) && cmd.TestValue(answer));
            requested=true;
            if(busy)push();
            const void* header=&cmd;
            auto opcode=PM4ItOpcode::WaitRegMem;
            if(mode&3){
                switch(opcode){
#include "wait151.inc"
                }
            }else{
                switch(opcode){
#include "wait150.inc"
                }
            }
            assert(!requested&&cmd.Test(0));
            ++cases;
            producer^=mix(seq+10000,26000);
#ifdef TEST_STREAM153
            if (!scenario) stream153.consume(i);
#endif
#ifdef TEST_RETRY225
            forceTail=false;
#endif
            DrainDrawPipe(2); // next actual dependency and completion of all work
        }
        assert(seq==done);
        finished=true;
    }
};
int main(int argc,char**argv){
    pin(6);
    unsigned count=argc>1?atoi(argv[1]):15, initial=argc>2?atoi(argv[2]):1;
    assert(count>=1 && initial<=count);
    Replay r;
    r.mode=3;
    for(r.scenario=1;r.scenario<=5;r.scenario++){
        w151={};
        r.finished=false;
        r.add(1,r.frame(10,10,5));r.add(2,r.peer());
        r.run(true);
        assert(!w151.skipped);
        if(r.scenario>1)assert(!w151.turn&&!w151.resume);
    }
#ifdef TEST_RETRY225
    // A peer needs two turns to answer. A newly overlapping write on
    // the second turn must restore the drain before the next real Test.
    for(unsigned scenario:{6u,7u}){
        r.scenario=scenario;
        r.finished=false;
        r.forcedDrains=0;
        w151={};
        r.add(1,r.frame(10,10,0));r.add(2,r.peer());
        r.run(true);
        assert(w151.turn==2);
        assert(w151.passed==(scenario==6?2u:0u));
        std::cerr<<"case "<<scenario<<" drains "<<r.forcedDrains<<" passed "<<w151.passed<<"\n";
        assert(r.forcedDrains==(scenario==6?8u:10u));
    }
#endif
    r.scenario=0;
    mt19937 rng(151);
#ifdef TEST_RELEASE152
    check152();
#ifdef TEST_STREAM153
#include "measure.inc"
#endif
    cout<<"eligible,rep,mode,ns,cpu,chains,skipped,irqs\n";
    // 7 repeats six eligible releases with immediate dependent reads.
    assert(count>=r.conflicts);
    for(unsigned eligible:{0u,3u,6u,7u}){
        r.eligible=eligible;
        for(int rep=-4;rep<36;++rep){
            array modes{0,3,4,7};shuffle(modes.begin(),modes.end(),rng);
            u64 expected=0;
            for(int m:modes){
                r.finished=false;r.mode=m;r.cases=0;
                r.seq=r.done=r.hash=r.producer=0;
                r.serial=r.issued=r.writes=r.irqs=r.digest=0;
                r.flow143={};r.pending_fences.clear();r.release152={};
                r.push();r.DrainDrawPipe(2);
                w151={};w145={};
                r.add(1,r.frame(eligible?(count+1)/2:0,count,initial));r.add(2,r.peer());
                auto w=r.stamp,c=cpu(),t=Common::FencedRDTSC();
                r.run(true);
                auto end=Common::FencedRDTSC(),total=cpu()-c+r.stamp-w;
                assert(!r.num_submits && r.cases==count && r.done==count+1+r.conflicts);
                assert(r.issued==3*r.conflicts && r.writes==r.issued && r.irqs==r.issued);
                if(!expected)expected=r.hash^r.producer^r.digest;
                assert(expected && expected==(r.hash^r.producer^r.digest));
                if(!eligible || !(m&4))assert(!r.release152.issued);
                if(rep>=0)cout<<eligible<<','<<rep<<','<<m<<','<<end-t<<','<<total<<','<<r.release152.issued<<','<<w151.skipped<<','<<r.irqs<<'\n';
            }
        }
    }
    return 0;
#endif
    cout<<"safe,rep,mode,ns,cpu,turn,passed,resume,skipped,dependent\n";
    for(unsigned safe:{0u,(count+1)/2,count}){
        for(int rep=-4;rep<36;++rep){
            array modes{0,1,2,3};shuffle(modes.begin(),modes.end(),rng);
            u64 expected=0;
            for(int m:modes){
                r.finished=false;r.mode=m;r.cases=0;
                r.seq=r.done=r.hash=r.producer=0;
                r.push();r.DrainDrawPipe(2);
                w151={};w145={};
                r.add(1,r.frame(safe,count,initial));r.add(2,r.peer());
                auto w=r.stamp,c=cpu(),t=Common::FencedRDTSC();
                r.run(true);
                auto end=Common::FencedRDTSC(),total=cpu()-c+r.stamp-w;
                assert(!r.num_submits && r.cases==count && r.done==count+1);
                if(!expected)expected=r.hash^r.producer;
                assert(expected && expected==(r.hash^r.producer));
                if(!safe)assert(!w151.skipped&&!w151.turn);
                if(rep>=0)cout<<safe<<','<<rep<<','<<m<<','<<end-t<<','<<total<<','<<w151.turn<<','<<w151.passed<<','<<w151.resume<<','<<w151.skipped<<','<<w151.dependent<<'\n';
            }
        }
    }
}
