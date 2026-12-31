"""Run DrawRec's vertex state decisions with empty, populated and reset layouts."""
from pathlib import Path
import subprocess
import tempfile
import unittest

VK = Path(__file__).resolve().parents[1]/'gpu/shadps4/video_core/renderer_vulkan'


class Recorder(unittest.TestCase):
    def test_empty_transitions(self):
        source = (VK/'vk_rasterizer.cpp').read_text()
        start = source.index('    const u32 num_buffers = v.num_buffers;', source.index('void Rasterizer::EmitVertexBuffers'))
        end = source.index('        skipped_layout102',start)
        code = r"""
#include "gow109_draw.h"
#include <cassert>
#include <vector>
using u32=unsigned;
struct State {
    u32 num_buffers{};
    std::vector<int> bindings,attributes,host_buffers,host_offsets,host_sizes;
} last_vertex102;
struct Scheduler { unsigned tick{}; unsigned VertexEpoch102(){return tick;} } scheduler;
struct Layout { bool emitted{}; unsigned count{}; } layout217;
unsigned vertex_epoch102=~0u, skipped_empty221{};
unsigned emit(State v) {
    bool dynamic_input=true, empty_input221=!v.num_buffers;
""" + source[start:end] + r"""
    }
    return sendLayout + 2*sendStreams;
}
int main() {
    State one{1,{1},{1},{5},{4},{3}};
    assert(emit({})==1);
    assert(emit({})==0);
    assert(emit(one)==3);
    assert(emit(one)==0);
    assert(emit({})==1);
    assert(emit({})==0);
    ++scheduler.tick;
    assert(emit({})==1);
    assert(emit(one)==3);
    assert(skipped_empty221==2);
}
"""
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d)/'state'
            subprocess.run(['g++','-std=c++20','-I',VK,'-x','c++','-','-o',exe],
                           input=code,text=True,check=True)
            subprocess.run([exe],check=True)
