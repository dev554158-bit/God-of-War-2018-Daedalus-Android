"""Test the applied R156 methods after running tests/r138/layers.py."""
from pathlib import Path
import os,subprocess as sp,sys,tempfile
here=Path(__file__).resolve().parent
v=Path(sys.argv[1]).resolve()/'candidate/gpu/shadps4/video_core'
vk=v/'renderer_vulkan'
def cut(path,a,b):
    s=path.read_text();i=s.index(a)
    return s[i:s.index(b,i)]
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    (tmp/'pages.inc').write_text(cut(v/'buffer_cache/memory_tracker.h','    void ForEachUploadRanges(', "    /// Call 'func'"))
    (tmp/'cache.inc').write_text(cut(vk/'vk_staging_buffer_pool.cpp','void StagingBufferPool::TickFrame()', 'void StagingBufferPool::TrimPressure155'))
    (tmp/'sparse.inc').write_text(cut(vk/'vk_runtime.cpp','    const bool bounded = copies.size() > 4;', '    if (needs_flush) {\n        FlushBarriers();'))
    (tmp/'gate.inc').write_text(cut(v/'amdgpu/liverpool.cpp','                while (!pending_fences.empty() &&\n                       rasterizer->DrawPipeReached', '\n            }\n        }\n        if (busy && !queued_label)'))
    (tmp/'bench.cpp').write_text((here/'checks.cpp').read_text())
    sp.run(['g++','-std=c++20','-pthread','-O2','-Wall','-Wextra','-Werror','-I',vk,'-I',v/'amdgpu',tmp/'bench.cpp','-o',tmp/'check'],check=True)
    for flags in ([],['RELEASE'],['PROTECT'],['PRESSURE'],['SPARSE'],['RELEASE','PROTECT','PRESSURE','SPARSE']):
        env={k:v for k,v in os.environ.items() if not k.startswith(('GOW','MESA'))}
        env.update(GOW109_SURFACES='1',GOW138_RAM_PROFILE='16')
        for k in ['RELEASE','PROTECT','PRESSURE','SPARSE']:
            if k not in flags:env['GOW156_NO_'+k]='1'
        sp.run([tmp/'check'],env=env,check=True,timeout=30)
