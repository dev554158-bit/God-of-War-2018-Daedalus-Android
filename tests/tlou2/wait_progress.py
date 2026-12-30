"""Run both actual PM4 wait branches with a flip arriving after the initial poll."""
import subprocess,sys,tempfile
from pathlib import Path
src=Path(sys.argv[1])/'gpu/shadps4/video_core/amdgpu/liverpool.cpp'
s=src.read_text()
helper=s[s.index('struct TlouWaitProgress'):s.index('};\n\n#define YIELD(name)')+2]
base=r'''
#include <cassert>
#include <cstdio>
#include <chrono>
#include <cstdint>
using VAddr=uintptr_t;
using u32=unsigned;
struct PM4CmdWaitRegMem {
    enum class MemSpace {Memory,Register};
    struct {MemSpace Value() const{return MemSpace::Memory;}} mem_space;
    unsigned ref=2,mask=~0u;
    template<class T> T Address() const{return 4;}
    bool Test(int v) const{return v==int(ref);}
};
namespace Vulkan { struct Rasterizer {
    int flushes=0,drains=0;
    bool DrawPipeIdle(){return drains!=0;}
    void DrainDrawPipe(unsigned){++drains;}
    void Flush(){++flushes;}
}; }
namespace Shader::Tlou2 {bool Enabled(){return true;}}
#define YIELD_GFX() pump()
#define YIELD_ASC(id) pump()
'''
with tempfile.TemporaryDirectory() as td:
    for part in s.split('case PM4ItOpcode::WaitRegMem: {')[1:]:
        block=part.split('// Generic WAIT_REG_MEM path.')[0]
        assert 'progress.Poll' in block and 'WaitVoLabel' not in block
        code=base+helper+'''
int main(){
 for(int delay: {0,1,2048}) {
    PM4CmdWaitRegMem packet0;
    auto header=&packet0;
    Vulkan::Rasterizer r; auto rasterizer=&r;
    int opcode=0, calls=0;
    struct {int reg_array;} regs{delay?1:2};
    auto pump=[&](){ assert(++calls<=delay); if(calls==delay)regs.reg_array=2; };
    do {'''+block+'''} while(false);
    assert(regs.reg_array==2 && calls==delay && r.flushes==(delay?1:0) && r.drains==1);
 }
}'''
        subprocess.run(['c++','-std=c++20','-x','c++','-','-o',td+'/wait'],input=code,text=True,check=True)
        subprocess.run([td+'/wait'],timeout=5,check=True)
print('Graphics and compute queue waits passed')
