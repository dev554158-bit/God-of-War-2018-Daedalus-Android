"""Exercise the actual Android slot retirement code without a Vulkan device."""
from pathlib import Path
import subprocess
import sys
import tempfile

source = (Path(sys.argv[1]) / "candidate/gpu/shadps4/video_core/renderer_vulkan/vk_swapchain_ahb.cpp").read_text()
assert source.index("RetireBlit150(image_index);") < source.index("ImportAcquire(image_index);")
assert source.index("last_blit150 = tick;") < source.index("ExportPresentReady(scheduler, tick);")
assert source.index("device.waitIdle()") < source.index("buffers.clear()")
first = source.index("void Swapchain::RetireBlit150")
body = source[first:source.index("\n}", first)+2]
stub = r"""
#include <cstdio>
#include <cassert>
using u32 = unsigned;
using u64 = unsigned long long;
namespace Gow140 {
u64 Now() { return 0; }
[[noreturn]] void Stop(const char*,int,u64,unsigned){ throw -1; }
}
struct Owner {
    u64 done=0, current=11, calls=0;
    bool lost=false;
    auto* GetWorkSemaphore(){return this;}
    u64 CurrentTick(){return current;}
    bool IsFree(u64 tick){return done>=tick;}
    void Wait(u64 tick){++calls; if(lost)throw -4; done=tick;}
};
struct Swapchain {
    struct Slot {u64 last_blit150{}; int release_fd=-1;} buffers[3];
    Owner* consumer141=nullptr;
    void RetireBlit150(u32);
};
"""
cases = r"""
int main(){
    Swapchain chain;
    Owner owner;
    auto& slots=chain.buffers;
    chain.RetireBlit150(0);
    chain.consumer141=&owner;
    slots[0]={9,42}; slots[1]={8,-1}; slots[2]={10,-1};
    chain.RetireBlit150(1);
    assert(owner.done==8 && owner.calls==1 && slots[1].last_blit150==0);
    assert(slots[0].last_blit150==9 && slots[2].last_blit150==10);
    chain.RetireBlit150(1);
    assert(owner.calls==1);
    owner.done=9;
    chain.RetireBlit150(0);
    assert(owner.calls==1 && slots[0].release_fd==42);
    owner.lost=true;
    try{ chain.RetireBlit150(2); assert(false); }catch(int e){assert(e==-4);}
    assert(slots[2].last_blit150==10);
    slots[0]={11,-1};
    try{ chain.RetireBlit150(0); assert(false); }catch(int e){assert(e==-1);}
    assert(owner.calls==2 && slots[0].last_blit150==11);
    chain={}; chain.RetireBlit150(0);
}
"""
with tempfile.TemporaryDirectory() as temp:
    exe = Path(temp) / "slots"
    subprocess.run(["g++","-std=c++20","-Wall","-Werror","-x","c++","-","-o",exe],
                   input=stub+body+cases, text=True, check=True)
    subprocess.run([exe],check=True,timeout=5)
print("AHB slot lifetime, fd ownership, generation reset and device loss checks passed")
