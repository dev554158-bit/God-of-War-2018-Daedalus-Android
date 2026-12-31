"""Compare real PM4 wait loops, ReadyQueues and DrawPipe with a synthetic peer.
For ReleaseMem, pass the --r150 and latest applied trees, followed by --release.
The synthetic mix exercises dependency policies, not Android frame timings.
"""
from pathlib import Path
import subprocess as sp,sys,tempfile,os
here=Path(__file__).resolve().parent
roots=[Path(x).resolve()/'candidate/gpu/shadps4/video_core' for x in sys.argv[1:3]]
def cut(s,a,b):
 i=s.index(a)
 return s[i:s.index(b,i)]
with tempfile.TemporaryDirectory() as tmp:
 out=Path(tmp)
 stream='--stream' in sys.argv[3:]
 release=stream or '--release' in sys.argv[3:]
 for n,root in enumerate(roots,150):
    amd=root/'amdgpu'
    s=(amd/'liverpool.cpp').read_text()
    body=s[s.index('Liverpool::Task Liverpool::ProcessCompute('):]
    wait=cut(body,'        case PM4ItOpcode::WaitRegMem: {','        case PM4ItOpcode::ReleaseMem:')
    if release:
        gate=cut(body,'                while (!pending_fences.empty()', '\n            }\n        }\n        if (busy && !queued_label)')
        if n==151: assert 'release152.CanAppend' in gate
        else: assert 'release152.CanAppend' not in gate
        (out/f'gate{n}.inc').write_text(gate)
    if n==151:
        # Compile independent ablations into the same binary.
        for flag,bit in [('RESUME',1),('TURN',2)]:
            start='static const bool '+flag.lower()+'151 = !std::getenv("GOW151_NO_'+flag+'");'
            assert start in wait
            wait=wait.replace(start,'const bool '+flag.lower()+'151 = mode & '+str(bit)+';')
    (out/f'wait{n}.inc').write_text(wait)
    loop=cut(s,'        curr_qid = -1;','        if (submit_done)')
    if n==150: old=loop
    assert old==loop
    (out/('oldloop.inc' if n==150 else 'newloop.inc')).write_text(loop)
 (out/'counts.inc').write_text(cut(s,'struct Wait145 {','thread_local Wait151 w151;')+'thread_local Wait151 w151;\n')
 (out/'task.inc').write_text(cut((amd/'liverpool.h').read_text(),'    struct Task {','    using CmdBuffer'))
 (out/'scheduler.h').write_text((here.parent/'r127/scheduler.h').read_text().replace('struct Schedule {','''#include "gow138_wait.h"
struct Schedule {
    AmdGpu::Poll138 poll138;
    bool backoff138=true;
    std::stop_token stoken;
    void CompleteSubmit134(){assert(num_submits.fetch_sub(1)>0);}''').replace('if(current)ready_queues.Publish(id);','ready_queues.Publish(id);').replace('else num_mapped_queues','if(!current)num_mapped_queues'))
 pipe=(root/'renderer_vulkan/vk_draw_pipe.h').read_text()
 assert pipe==(roots[0]/'renderer_vulkan/vk_draw_pipe.h').read_text()
 (out/'candidate.inc').write_text(pipe[pipe.index('namespace Vulkan {'):])
 host=(here.parent/'r138/pipe.cpp').read_text().split('#include "baseline.inc"')[0]
 # The host-only replay can run inside a smaller Linux cpuset.
 cpus=sorted(os.sched_getaffinity(0))
 if not {6,7}.issubset(cpus):
    host=host.replace('CPU_SET(n,&s);',f'CPU_SET((n==6?{cpus[0]}:{cpus[-1]}),&s);')
 (out/'host.h').write_text(host)
 pm=(here.parents[1]/'gpu/shadps4/video_core/amdgpu/pm4_cmds.h').read_text().split('struct PM4CmdWaitRegMem {')[1]
 (out/'op.inc').write_text(cut(pm,'    enum class Engine','    PM4Type3Header'))
 (out/'test.inc').write_text(cut(pm,'    bool TestValue','\n};'))
 extra=['-DTEST_RETRY225'] if '--retry225' in sys.argv else []
 if stream:
    sys.path.insert(0,str(here.parent/'r153'))
    from prepare import prepare
    extra=prepare(roots,out,cut)
 sp.run(['g++',*extra,'-std=c++20','-pthread','-O3',*(['-DTEST_RELEASE152'] if release else []),'-I',out,'-I',amd,'-I',root,here/'flow.cpp','-o',out/'flow'],check=True)
 sp.run([out/'flow',*[arg for arg in sys.argv[3:] if arg not in ('--release','--stream','--retry225')]],check=True,timeout=100)
