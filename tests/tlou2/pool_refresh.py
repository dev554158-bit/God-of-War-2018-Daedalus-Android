"""A semaphore refresh can free a slot either before or after the search cursor."""
from pathlib import Path
import tempfile, subprocess, sys
src=Path(sys.argv[1])/'gpu/shadps4/video_core/renderer_vulkan/vk_resource_pool.cpp'
s=src.read_text()
body=s[s.index('std::size_t ResourcePool::CommitResource()'):s.index('std::size_t ResourcePool::ManageOverflow()')]
test=r'''
#include <cassert>
#include <optional>
#include <vector>
#include <cstdint>
using u64=uint64_t;
struct Semaphore {
    u64 known=1;
    void Refresh(){known=3;}
    u64 KnownGpuTick(){return known;}
    u64 CurrentTick(){return 7;}
};
struct ResourcePool {
    Semaphore sem;
    Semaphore* work_semaphore=&sem;
    std::vector<u64> ticks{4,4,4};
    std::size_t hint_iterator=1;
    std::size_t CommitResource();
    std::size_t ManageOverflow(){ticks.push_back(0); return ticks.size()-1;}
};
BODY
int main(){
    for (unsigned slot=0;slot<3;slot++) {
        ResourcePool p;
        p.ticks[slot]=3;
        assert(p.CommitResource()==slot && p.ticks[slot]==7 && p.ticks.size()==3);
    }
    ResourcePool busy;
    assert(busy.CommitResource()==3 && busy.ticks.size()==4);
}
'''.replace('BODY',body)
with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(['c++','-std=c++20','-x','c++','-','-o',tmp+'/pool'],input=test,text=True,check=True)
    subprocess.run([tmp+'/pool'],check=True)
print("Vulkan refreshed slots and busy pool OK")
