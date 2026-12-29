"""Run after tests/r138/layers.py OUT. Pass --bench for the optional two-core replay."""
import os, subprocess as sp, sys, tempfile
from pathlib import Path
here=Path(__file__).resolve().parent
v=Path(sys.argv[1]).resolve()/'candidate/gpu/shadps4/video_core'
vk=v/'renderer_vulkan'
am=v/'amdgpu'
def cut(file,start,end):
    s=file.read_text()
    i=s.index(start)
    return s[i:s.index(end,i)]

launch=here.parents[1]/'tools/android/bionic/run-bionic.sh'
shell=cut(launch,'unset GOW159_MODEL','low=$(setting gow2018_low)')
assert 'std::getenv("GOW159_MODEL")' in (vk/'vk_compute_pipeline.cpp').read_text()
for name,brand,selection in [('SM-S938B','samsung','720p'),('NX789J','nubia','720p'),
                              ('SM-S938B','samsung','gsr720q'),('SM-S938B','other','720p'),
                              ('SM-S938B','samsung','fsr1080q'),('SM-S938B','samsung','540p')]:
    env=dict(os.environ, handset=name, brand=brand, selection=selection, GOW159_MODEL='old')
    cmd='getprop(){ if [ "$1" = ro.product.model ]; then echo "$handset"; else echo "$brand"; fi; }\n'
    actual=sp.check_output(['sh','-eu','-c',cmd+shell+'echo "${GOW159_MODEL:-}"'],env=env,text=True).strip()
    assert actual==('SM-S938B' if (name,brand,selection)==('SM-S938B','samsung','720p') else '')
with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp)
    def inc(name,data): (t/(name+'.inc')).write_text(data)
    inc('host', (here.parent/'r138/pipe.cpp').read_text().split('#include "baseline.inc"')[0].replace('#include "scheduler.h"',''))
    raw=(vk/'vk_draw_pipe.h').read_text()
    inc('pipe',raw[raw.index('namespace Vulkan {'):])
    pm=am/'pm4_cmds.h'
    inc('op',cut(pm,'    enum class Engine : u32 { Me = 0u, Pfp = 1u };','    PM4Type3Header'))
    inc('test',cut(pm,'    bool TestValue(u32 value) const','\n};'))
    inc('forward',cut(am/'liverpool.cpp','template<class Fence>\nbool ForwardRelease86','struct ComputeLabel'))
    inc('guard',cut(vk/'vk_rasterizer.cpp','bool Rasterizer::OwnsLabel160','bool Rasterizer::TryRelease156'))
    inc('pages',cut(v/'page_manager.cpp','        auto perms = cached_pages[base_page + start_range.first]', '        // Add pending (un)protect action').replace('static const bool skip160 = !std::getenv("GOW160_NO_PAGE_SKIP");', 'const bool skip160 = skip;')+'    release_pending();')
    inc('borrow',cut(vk/'vk_staging_buffer_pool.cpp','    const u64 max_size = std::max(size + size / 4','    if (!best) {'))
    inc('exact',cut(vk/'vk_runtime.cpp','    static const bool exact160','    const auto insert ='))
    exe=t/'checks'
    sp.run(['g++','-std=c++20','-O3','-pthread','-I',t,'-I',am,'-I',v.parent,here/'test.cpp',
            vk/'vk_barrier_tracker.cpp','-o',exe],check=True)
    env={k:v for k,v in os.environ.items() if not k.startswith('GOW')}
    sp.run([exe],env=env,check=True)
    if '--bench' in sys.argv:
        sp.run([exe,'bench'],env=env,check=True,timeout=60)
