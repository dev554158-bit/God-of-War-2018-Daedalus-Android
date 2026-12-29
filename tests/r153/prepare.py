"""Run tests/r151/run.py R150_TREE NEW_TREE --stream on Linux, CPUs 2,3,6,7.
Use tests/r138/layers.py R150_TREE --r150 and layers.py NEW_TREE first.
The guest, staging allocation and submit endpoint are host stand-ins.
"""
from pathlib import Path

def prepare(roots,out,cut):
    old,v=roots
    for path in ('buffer_cache/buffer_cache.cpp','buffer_cache/region_manager.h',
                 'renderer_vulkan/vk_scheduler.h'):
        assert (old/path).exists()
    shim=v.parents[1]/'shim'
    pool=(shim/'gow3_copy.cpp').read_text()
    assert pool==(old.parents[1]/'shim/gow3_copy.cpp').read_text()
    assert (v/'buffer_cache/buffer_cache.cpp').read_text().count('single153')>=2
    assert (v/'renderer_vulkan/vk_scheduler.cpp').read_text().count('FlushSubmit153();')==1
    # Keep the real queue, epoch callbacks, wait loop and worker count.
    # Pin test workers separately from the DrawPipe worker.
    pool=pool[pool.index('namespace Gow3Copy {'):]
    pool=pool.replace('Gow3Threads::Available() / 4','Gow3Threads::Available() / 4u')
    pool=pool.replace('Common::SetCurrentThreadName(("gow3:Copy" + std::to_string(index)).c_str());','pin(2+index);')

    (out/'pool.inc').write_text(pool)
    s=(v/'buffer_cache/buffer_cache.cpp').read_text()
    s=cut(s,'        static const bool split121','    const auto copy = [&](std::size_t i)')
    s=s.replace('static const bool split153 = !std::getenv("GOW153_NO_SPLIT");','const bool split153 = mode153 & 8;')
    s=s.replace('static const bool busy154 = !std::getenv("GOW154_NO_BUSY");','const bool busy154 = mode153 & 64;')
    # All groups in this replay fit in the inline storage.
    s=s.replace('boost::container::small_vector<HostCopy, 8>', 'InlineGroup<HostCopy, 8>')
    (out/'upload.inc').write_text(s)
    s=(v/'buffer_cache/region_manager.h').read_text()
    (out/'expand.inc').write_text(cut(s,'                        auto lo = first;', '\n                    } else {'))
    s=(v/'renderer_vulkan/vk_scheduler.h').read_text()
    s=cut(s,'    void FlushSubmit153()', '    /// Runs ' + chr(96) + 'copy')
    s=s[:s.index('        static const bool local153')]+'        const bool local153 = mode153 & 32;\n'+s[s.index('        if (!local153'):]
    (out/'tail.inc').write_text(s)
    timer=(shim/'gow3_toggles.h').read_text()
    (out/'timer.inc').write_text(cut(timer,'inline std::atomic<std::uint64_t> sync_recording_ns','/// GPU thread rusage'))
    s=(v/'renderer_vulkan/vk_scheduler.cpp').read_text()
    body=cut(s,'void Scheduler::WaitHostCopies()', 'void Scheduler::KickRecording(')
    body=body[:body.index('    static const bool middle154')]+'    const bool middle154 = mode153 & 256;\n'+body[body.index('    const bool medium ='):]
    oldbody=cut((old/'renderer_vulkan/vk_scheduler.cpp').read_text(),'void Scheduler::WaitHostCopies()', 'void Scheduler::KickRecording(')
    (out/'join.inc').write_text(oldbody.replace('Scheduler::WaitHostCopies','OldJoin')+body.replace('Scheduler::WaitHostCopies','NewJoin'))
    sparse=(shim/'gow3gpu.cpp').read_text()
    (out/'sparse.inc').write_text(cut(sparse,'void MemoryManager::CopySparseMemory(', 'bool MemoryManager::TryWriteBacking(').replace('MemoryManager::',''))
    return ['-DTEST_STREAM153','-I',Path(__file__).resolve().parent,'-I',v.parent,'-I',shim]
