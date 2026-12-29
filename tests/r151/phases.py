"""Check sampled producer intervals across two alternating submission threads."""
import subprocess as sp
import sys, tempfile, re
from pathlib import Path

v = Path(sys.argv[1]).resolve() / 'candidate/gpu/shadps4/video_core'
s = (v/'renderer_vulkan/vk_scheduler.cpp').read_text().split('void Scheduler::SubmitExecution(')[1]
def cut(start, end):
    a = s.index(start)
    return s[a:s.index(end, a)]
src = r'''
#include <cassert>
#include <barrier>
#include <thread>
#include "gow140_trace.h"
using u64 = std::uint64_t;
namespace Common { u64 FencedRDTSC() { return Gow140::Now(); } }
struct Scheduler {
    u64 lastCpu145{},lastTid145{},lastExit145{};
    void submit(u64 signal_value, bool trace141) {
''' + cut('    const auto enter145', '    std::unique_lock serial141') + '''
    static std::mutex lock;
    std::scoped_lock guard(lock);
    lastCpu145 = Gow140::ThreadCpu145();
''' + cut('    lastTid145 = tid145;', '    serial141.unlock();') + cut('    if (trace141) {\n        if (from151.owner', '        std::fprintf(stderr,"GOW145 submit') + '''
        }
    }
};
int main(){
    Scheduler one,other;
    std::barrier sync(2);
    auto run=[&](u64 i){
        Gow140::stage152.idleNs=999;
        one.submit(i,false);
        assert(!Gow140::stage152.idleNs);
        sync.arrive_and_wait();
        Gow140::stage152.copyJoins=i;
        Gow140::stage152.localNs=30+i;
        Gow140::stage152.poolJoinNs=40+i;
        Gow140::stage152.releaseTicks=10+i;
        Gow140::stage152.waitTicks=20+i;
        one.submit(i+2,true);
        assert(!Gow140::stage152.releaseTicks && !Gow140::stage152.waitTicks);
        assert(!Gow140::stage152.copyJoins && !Gow140::stage152.localNs && !Gow140::stage152.poolJoinNs);
        other.submit(i+4,true);
    };
    std::jthread worker(run,1);
    run(2);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'phases'
    sp.run(['g++','-std=c++20','-pthread','-I',v,'-Wall','-Werror=format',
            '-x','c++','-o',exe,'-'],input=src,text=True,check=True)
    log=sp.run([exe],text=True,check=True,capture_output=True,timeout=5).stderr
    phases=[dict(re.findall(r'(\w+)=(\w+)',l)) for l in log.splitlines()
            if l.startswith('GOW152 phases')]
    assert len(phases)==2 and len({x['tid'] for x in phases})==2
    for d in phases:
        i=int(d['from'])
        assert i in (1,2) and int(d['to'])==i+2 and int(d['idleNs'])==0
        assert int(d['copyJoins'])==i and int(d['localCopyNs'])==30+i and int(d['poolHelpAndWaitNs'])==40+i
        assert int(d['releaseTicks'])==10+i and int(d['regTicks'])==20+i
print('Thread attribution, interval reset and scheduler separation passed')
