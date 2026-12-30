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
    unsigned tick=1;
    unsigned CurrentTick() const {return tick;}
    std::queue<std::pair<unsigned,std::function<void()>>> q;
    void EnqueueSubmitted(unsigned submitted,std::function<void()> f){assert(submitted+1==tick);q.emplace(submitted,std::move(f));}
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
print("1024 submitted GPU signals in FIFO order, no early or duplicate writes")
