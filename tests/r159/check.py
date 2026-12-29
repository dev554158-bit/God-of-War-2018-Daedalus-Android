"""Run after python3 tests/r138/layers.py OUT."""
from pathlib import Path
import subprocess
import sys
import tempfile

v = Path(sys.argv[1]).resolve() / 'candidate/gpu/shadps4/video_core/renderer_vulkan'
r = (v/'vk_rasterizer.cpp').read_text()
p = (v/'vk_compute_pipeline.cpp').read_text()
k = (v/'vk_presenter.cpp').read_text()
assert 'Gow159::display(n, sample.peak)' in k
assert 'std::getenv("GOW2018_FSR") || std::getenv("GOW2018_GSR2")' in p
assert 'dim_x==160 && dim_y==90 && dim_z==1 && !upscaler->Enabled()' in r
assert 'src.GetImage()!=dst.GetImage()' in r
assert 'im.info.size.width != 1280 || im.info.size.height != 720' in r
probe = r[r.index('static void CheckResolve159'):r.index('void Rasterizer::DispatchRecord')]
assert 'scheduler.Record(' in probe and 'scheduler.DeferPriorityOperation(' in probe
assert all(word not in probe for word in ['.Wait(', '.Flush(', '.CommandBuffer(', 'fwrite', 'fopen'])
assert 'std::swap(b.oldLayout,b.newLayout)' in probe
with tempfile.TemporaryDirectory() as d:
    test = Path(d)/'boot'
    subprocess.run(['g++','-std=c++20','-pthread','-Wall','-Wextra','-Werror','-O2','-I',v,
                    Path(__file__).with_name('test.cpp'),'-o',test],check=True)
    subprocess.run([test],check=True,timeout=15)
