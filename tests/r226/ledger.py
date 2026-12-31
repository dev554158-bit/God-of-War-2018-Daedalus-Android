"""Run with the root of the Android tree after applying all renderer patches."""
from pathlib import Path
import subprocess,sys,tempfile
vk=Path(sys.argv[1])/'gpu/shadps4/video_core/renderer_vulkan'
source=(vk/'vk_pipeline_serialization.cpp').read_text()
def cut(a,b):
 i=source.index(a)
 return source[i:source.index(b,i)]
code=r"""
#include <bits/stdc++.h>
#include "gow223_batch.h"
using u32=unsigned;
using u64=std::uint64_t;
namespace Common {
enum class ThreadPriority {Low};
void SetCurrentThreadName(const char*){}
void SetCurrentThreadPriority(ThreadPriority){}
}
#define LOG_ERROR(...)
namespace Gow196 {struct {bool enabled=true; std::set<u64> done;} progress;}
namespace Gow197 {struct Mem {bool defer(int){return false;}}; Mem Sample(){return {};}}
struct PipelineCache {struct WarmupPool;};
""" + cut('struct PipelineCache::WarmupPool {','void RegisterPipelineData(') + r"""
int main(){
    using WarmupPool=PipelineCache::WarmupPool;
    auto workers223=std::make_unique<WarmupPool>(2);
    Gow223::Batch batch223;
    workers223->batch223=&batch223;
    bool offline165=true;
    unsigned num_pipelines=0;
    std::barrier gate(2);
    std::set<u64> expected;
""" + cut('    auto flush223=', '    auto load223=') + r"""
    for(u64 tag196=0;tag196<2277;++tag196){
        bool is_compute=tag196%19==18;
        bool result=true;
        if(is_compute) flush223(num_pipelines);
        else {
            batch223.tag=tag196;
            batch223.Submit(*workers223,[&,tag196] {
                if(tag196<2)gate.arrive_and_wait();
                if(tag196%113==0) throw std::runtime_error("interrupted");
                return tag196%23!=0;
            });
        }
        if(is_compute||(tag196%113 && tag196%23))expected.insert(tag196);
        std::vector<int> original180;
        auto hash180=[](auto&){return 0;};
        struct Fake {void Add(int,const std::vector<int>&){}} sources180;
""" + cut('            if (result) {\n                // Compute builds','    };\n    if (local166)') + r"""
        assert(num_pipelines-batch223.count==Gow196::progress.done.size());
    }
    flush223(num_pipelines);
    assert(Gow196::progress.done==expected && expected.size()==num_pipelines);
    std::cout<<"mixed ledger OK "<<expected.size()<<" accepted, "<<batch223.failed<<" failed\n";
}
"""
with tempfile.TemporaryDirectory() as temp:
    exe=Path(temp)/'ledger'
    subprocess.run(['g++','-std=c++20','-O2','-pthread','-I',vk,'-x','c++','-','-o',exe],
                   input=code,text=True,check=True)
    subprocess.run([exe],timeout=10,check=True)
