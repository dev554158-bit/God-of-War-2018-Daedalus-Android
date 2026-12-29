"""Host replay of FIFO label retirement and page grouping. Requires Linux with
cores 6 and 7 available. Run with the directory prepared by r138/layers.py.
Logical frames contain six intervening dispatches and 28 disjoint records.
Modes: 0 baseline, 1 prefix, 2 page grouping, 3 both. The draw work, signal
and page tracker are stand-ins. The DrawPipe and mprotect are real.
"""
import tempfile,sys,os
from pathlib import Path
import subprocess
v=Path(sys.argv[1]).resolve()/'candidate/gpu/shadps4/video_core'
here=Path(__file__).resolve().parent
prefix=(here.parent/"r138/pipe.cpp").read_text().split('#include "baseline.inc"')[0].replace('#include "scheduler.h"','')
pipe=(v/'renderer_vulkan/vk_draw_pipe.h').read_text()
base=(here/"checks.cpp").read_text()
prefix+=pipe[pipe.index('namespace Vulkan {'):]+'\n'
s=prefix+base[base.index('using namespace AmdGpu;'):base.index('struct Host {')]
src=(v/'amdgpu/liverpool.cpp').read_text()
i=src.index('                while (!pending_fences.empty() &&\n                       rasterizer->DrawPipeReached')
gate=src[i:src.index('\n            }\n        }\n        if (busy && !queued_label)',i)]
gate=gate.replace('static const bool retry156 = !std::getenv("GOW156_NO_RELEASE");','const bool retry156 = mode&1;')
s+="""
int mode;
struct Job{u64 sequence,cost;};
struct Host{
    Host* rasterizer=this;
    Gate141 gate141;
    Flow142 flow142;
    Flow143 flow143;
    Release152 release152;
    deque<Pending> pending_fences;
    u64 generation=0,ack=0,hash=0,issued=0;
    static inline u64 spin(u64 n,unsigned cost){
        while(cost--)n=(n^(n>>15))*0x9e3779b185ebca87ULL;
        return n;
    }
    static void consume(void* ptr,const u8* p,u32 n){
        Host& h=*static_cast<Host*>(ptr);
        Job j;assert(n==sizeof(j));memcpy(&j,p,n);h.run(j);
    }
    void run(Job j){
        assert(j.sequence==++ack);
        hash^=spin(j.sequence,j.cost);
    }
    Vulkan::DrawPipe pipe{consume,this};
    void send(unsigned cost){
        Job j{++generation,cost};
        memcpy(pipe.Begin(sizeof(j)),&j,sizeof(j));pipe.Commit(sizeof(j));
    }
    bool DrawPipeReached(u64 x){return pipe.Reached(x);}
    u64 DrawPipeHead(){return pipe.Head();}
    bool TryPrefix140(u64 x){return pipe.TryPrefix140(x);}
    bool OwnsLabel160(u64,u64,u64)const{return false;}
    bool WaitPrefix160(u64,u64)const{return false;}
    bool CanQueueLabel(const PM4CmdReleaseMem&){return true;}
    void issue(){
        PM4CmdReleaseMem packet{4096,{}};
        const void* header=&packet;
        bool queued_label=false, paired143=false,chained152=false,prefix156=false,gapQueued160=false;
        unsigned vqid=1;
""" +gate+"""
        if(queued_label){send(80);issued++;}
        else {pipe.Drain(1,false,18);run({++generation,80});}
    }
};
"""
page=(v/'buffer_cache/memory_tracker.h').read_text()
page=page[page.index('    void ForEachUploadRanges('):page.index("    /// Call 'func'",page.index('    void ForEachUploadRanges('))].replace('static const bool join156 = !std::getenv("GOW156_NO_PROTECT");','const bool join156 = mode&2;')
s+=base[base.index('using CopyRange'):base.index('static unsigned pages()')].replace('#include "pages.inc"',page).replace('struct RegionManager {','char* mem; struct RegionManager {').replace('++calls;','++calls;assert(mprotect(mem+(at/4096)*4096,((at%4096)+bytes+4095)/4096*4096,PROT_READ)==0);')
s+="""
int main(){
    pin(6);Host h;
    mem=(char*)mmap(nullptr,64*4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(mem!=MAP_FAILED);
    memset(mem,3,64*4096);
    mt19937 rand(156);
    for(int first:{80,1200,6400}){
        u64 expected=0;
        for(int rep=-2;rep<13;rep++){
            array flags{0,1,2,3};shuffle(flags.begin(),flags.end(),rand);
            for(int m:flags){
                mode=m;
                h.ack=h.generation=h.hash=h.issued=0;
                h.release152={};
                vector<CopyRange> ranges;
                for(unsigned i=0;i<32;i++)if(i%8!=7)ranges.emplace_back(i*4096+50,1400);
                u64 checksum=0;
                auto start=Common::FencedRDTSC();
                for(int frame=0;frame<32;frame++){
                    for(int i=0;i<6;i++){
                        h.pending_fences.clear();
                        auto prev=h.pipe.Head();
                        h.send(first);
                        h.pending_fences.push_back({4096,8,prev,h.pipe.Head(),1,true});
                        h.send(19000);
                        h.issue();
                        checksum^=Host::spin(31+i+frame,12500);
                        h.pipe.Drain(2,false,6);
                        assert(h.ack==h.generation);
                    }
                    Tracker t;
                    t.ForEachUploadRanges(0,ranges,false,[&](u64 a,u64){checksum+=a;},[]{});
                    assert(mprotect(mem,64*4096,PROT_READ|PROT_WRITE)==0);
                }
                auto ns=Common::FencedRDTSC()-start;
                if(!expected)expected=h.hash^checksum;
                assert((h.hash^checksum)==expected);
                if(rep>=0)cout<<first<<','<<rep<<','<<m<<','<<double(ns)/32e6<<','<<h.release152.tried156<<','<<h.release152.retired156<<','<<h.issued<<'\\n';
            }
        }
    }
}
"""
raw=(v/'renderer_vulkan/vk_rasterizer.cpp').read_text()
method=raw[raw.index('bool Rasterizer::TryRelease156'):raw.index('void Rasterizer::DrainDrawPipe')].replace('Rasterizer::','')
s=s.replace('int mode;', 'namespace Gow140 { struct Stage{u64 releaseTicks{};} stage152; } namespace AmdGpu{enum class PM4ItOpcode{ReleaseMem=1};} int mode;')
s=s.replace('    bool TryPrefix140(u64 x){return pipe.TryPrefix140(x);}', '    Vulkan::DrawPipe* draw_pipe=&pipe; unsigned spent156{};bool OnStageA(){return true;} '+method).replace('pipe.Drain(1,false,18);run','pipe.Drain(1,false,18-spent156);spent156=0;run')
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    source=tmp/'bench.cpp'
    source.write_text(s.replace('using u64=unsigned long long;', '#include <sys/mman.h>'))
    subprocess.run(['g++','-std=c++20','-O3','-pthread','-I',v/'amdgpu',source,'-o',tmp/'bench'],check=True)
    subprocess.run([tmp/'bench'],check=True,timeout=90,env={k:v for k,v in os.environ.items() if not k.startswith('GOW')})
