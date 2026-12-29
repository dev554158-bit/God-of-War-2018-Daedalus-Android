"""Run after tests/r138/layers.py OUT. No device files required."""
from pathlib import Path
import os
import subprocess as sp
import sys
import tempfile

here = Path(__file__).resolve().parent
base = Path(sys.argv[1]).resolve() / 'candidate/gpu/shadps4'
vk = base / 'video_core/renderer_vulkan'
def extract(file, start, end):
    src = (vk / file).read_text()
    pos = src.index(start)
    return src[pos:src.index(end, pos)]

assert (vk / 'vk_rasterizer.cpp').read_text().count('runtime.FlushBarriers(true);') == 2
assert 'const auto epoch = h.hdr55.begin(addr);' in (vk.parent / 'buffer_cache/buffer_cache.cpp').read_text()
with tempfile.TemporaryDirectory() as directory:
    d = Path(directory)
    (d/'scheduler.inc').write_text(extract('vk_scheduler.h', '    void PrepareIndirect122(', '    Desc61& Descriptor61()'))
    (d/'end.inc').write_text(extract('vk_scheduler.cpp', 'void Scheduler::EndRendering()', 'void Scheduler::TraceDirectRecording'))
    (d/'dispatch.inc').write_text(extract('vk_runtime.cpp', '    static const bool keep158', '    if (auto* p = GpuProfiler::Get();'))
    (d/'sample.inc').write_text(extract('vk_presenter.cpp', 'struct Sample158', 'static void Startup158'))
    probe = extract('vk_presenter.cpp', 'static void Startup158', '// gow3: raw copy')
    assert 'scheduler.DeferPriorityOperation' in probe and 'scheduler.Wait' not in probe
    assert 'fwrite' not in probe and 'scheduler.Flush' not in probe
    exe = d/'test'
    sp.run(['g++', '-std=c++20', '-pthread', '-O2', '-Wall', '-Wextra', '-Werror',
            '-I', base, '-I', d, here/'test.cpp', vk/'vk_barrier_tracker.cpp', '-o', exe],check=True)
    for mask in [0, 1, 2, 4, 7]:
        env = {k:v for k,v in os.environ.items() if not k.startswith('GOW158_')}
        for i, feature in enumerate(['HDR','RANGES','COMPUTE']):
            if not (mask & (1 << i)):
                env['GOW158_NO_'+feature] = '1'
        sp.run([exe, str(mask)], env=env, check=True, timeout=30)
