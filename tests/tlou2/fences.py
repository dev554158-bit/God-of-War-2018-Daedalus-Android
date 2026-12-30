"""Exercise the production enqueue path against a manually advanced timeline."""
from pathlib import Path
import sys, subprocess, tempfile
root=Path(sys.argv[1])/'gpu/shadps4/video_core'
s=(root/'renderer_vulkan/vk_scheduler.h').read_text()
start=s.index('    void SignalAfterGpu(')
method=s[start:s.index('\n    }',start)+6]
source=r'''
#include <atomic>
#include <cstdio>
#include <memory>
#include <functional>
#include <queue>
#include <cassert>
#include <vector>
struct Timeline {
    std::atomic<unsigned> deferred_signals_issued{};
    std::shared_ptr<std::atomic<unsigned>> deferred_signals_done=std::make_shared<std::atomic<unsigned>>(0);
    bool recording_threaded=true;
    unsigned tick=1,finished=0,copies=0;
    void WaitHostCopies(){++copies;}
    void Finish(){assert(copies==2*finished+1);finished=tick++;}
    std::queue<std::pair<unsigned,std::function<void()>>> q;
    void DeferPriorityOperation(std::function<void()> f){q.emplace(tick,std::move(f));}
    void Flush(){++tick;}
    void complete(unsigned gpu) {
        assert(gpu<tick);
        while (!q.empty() && q.front().first<=gpu) {
            q.front().second();
            q.pop();
        }
    }
    METHOD
};
int main(){
    Timeline direct;
    direct.recording_threaded=false;
    for(unsigned i=1;i<=1024;i++){
        unsigned count=0;
        direct.SignalAfterGpu([&]{assert(direct.finished==i && direct.copies==2*i); ++count;});
        assert(count==1 && direct.q.empty() && direct.deferred_signals_issued==0);
    }
    Timeline t;
    std::vector<unsigned> writes;
    for (unsigned i=1;i<=1024;i++) t.SignalAfterGpu([&,i]{writes.push_back(i);});
    assert(writes.empty() && t.deferred_signals_issued==1024);
    for (unsigned i=0;i<=1024;i++) {
        t.complete(i); t.complete(i);
        assert(writes.size()==i && *t.deferred_signals_done==i);
        if (i) assert(writes.back()==i);
    }
}
'''.replace('METHOD',method)
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'timeline'
    subprocess.run(['c++','-std=c++20','-O2','-x','c++','-','-o',exe],input=source,text=True,check=True)
    subprocess.run([exe],check=True)
print("1024 direct and 1024 queued GPU signals in FIFO order, no early or duplicate writes")
