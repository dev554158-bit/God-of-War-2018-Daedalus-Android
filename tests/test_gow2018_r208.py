import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
B = ROOT / 'tools/android/bionic'

class R208(unittest.TestCase):
    def test_factor_only_for_game(self):
        src = (B/'run-bionic.sh').read_text()
        block = src[src.index('unset GOW208_ZEROFG'):src.index('chip=$(')]
        for action in ('game','precompile','vulkan'):
            for value in ('','1','2','3','4','5','-1','2x'):
                got = subprocess.check_output(['sh','-eu','-c',
                    'setting() { echo "$value"; }\n' + block + '\necho "${GOW208_ZEROFG:-1}"'],
                    env=dict(os.environ, action=action, value=value, GOW208_ZEROFG='4'), text=True)
                self.assertEqual(got.splitlines()[-1],
                                 value if action=='game' and value in ('2','3','4') else '1')

    def test_sparse_bindings(self):
        diff = (B/'gow2018-r208.patch').read_text()
        body = '\n'.join(line[1:] for line in diff.splitlines() if line.startswith('+'))
        setup = body[body.index('    const RingBinding* cursor208'):body.index('        const RingBinding* ring = nullptr;')]
        step = body[body.index('        const RingBinding* ring = nullptr;'):body.index('            --left208;')+len('            --left208;')]
        src = """
#include <cassert>
using u32=unsigned;
struct RingBinding { u32 index; };
struct Stage { int id; };
struct RingStage { Stage* info; RingBinding* bindings; u32 count; };
int main(){
    Stage stages[3]{};
    for (u32 mask=0;mask<65536;++mask) {
        RingBinding bindings[16];
        u32 count=0;
        for (u32 i=0;i<16;++i) if(mask&(1u<<i)) bindings[count++]={i};
        RingStage ring_stages[]={{&stages[0],nullptr,0},{&stages[1],bindings,count}};
        u32 num_ring_stages=2;
        for (auto& stage:stages){
""" + setup + """
            for(u32 buffer_index=0;buffer_index<16;++buffer_index){
""" + step + """
                }
                bool expected=&stage==&stages[1] && (mask&(1u<<buffer_index));
                assert(bool(ring)==expected && (!ring || ring->index==buffer_index));
            }
        }
    }
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe=Path(tmp)/'ring'
            subprocess.run(['c++','-std=c++20','-O2','-x','c++','-','-o',exe],input=src,text=True,check=True)
            subprocess.run([exe],check=True)
