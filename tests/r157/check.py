"""Run after python3 tests/r138/layers.py OUT, using python3 tests/r157/check.py OUT."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

root = Path(sys.argv[1]).resolve() / 'candidate/gpu/shadps4/video_core/renderer_vulkan'
def part(file, start, end):
    source = (root / file).read_text()
    i = source.index(start)
    return source[i:source.index(end, i)]

present = (root / 'vk_presenter.cpp').read_text()
assert 'frame->transfer_src157 = false;' in part('vk_presenter.cpp', 'Frame* Presenter::PrepareBlankFrame', 'auto& scheduler')
assert 'WaitFrame156(frame);' in part('vk_presenter.cpp','Frame* Presenter::PrepareLastFrame','if (frame->transfer_src157) return frame;')
assert 'info.AddWait(frame->ready_semaphore, frame->ready_tick);' in present
assert 'completion.AddWait(frame->ready_semaphore, frame->ready_tick);' in present
for side in ('pre', 'post'):
    assert 'count157, '+side+'_barriers.data()' in present
    barriers = part('vk_presenter.cpp', 'const std::array '+side+'_barriers{', 'cmdbuf.pipelineBarrier(')
    assert barriers.index('.image = swapchain_image') < barriers.index('.image = frame->image')
pp = (root / 'host_passes/pp_pass.cpp').read_text()
for key in ('ImageLayout::eTransferSrcOptimal','AccessFlagBits2::eTransferRead','PipelineStageFlagBits2::eTransfer'):
    assert 'frame.transfer_src157 ? vk::'+key in pp
sched = (root / 'vk_scheduler.cpp').read_text()
assert '.storeOp = keep_depth157 ? vk::AttachmentStoreOp::eNone : store125' in sched
assert '.storeOp = store125,' in part('vk_scheduler.cpp','const vk::RenderingAttachmentInfo stencil_attachment','const vk::RenderingInfo rendering_info')
assert 'a.image_layout == b.image_layout' in (root/'vk_scheduler.h').read_text()

pieces = {
    'present': part('vk_presenter.cpp','    static const bool direct157','    VideoCore::ImageViewInfo view_info') +
               part('vk_presenter.cpp','    frame->transfer_src157 = regular157','    if (frame->transfer_src157) {'),
    'count': part('vk_presenter.cpp','        const u32 count157','        const std::array pre_barriers'),
    'reload': part('vk_scheduler.cpp','static unsigned ReloadMask101','void Scheduler::BeginRendering('),
    'skip': part('vk_scheduler.cpp','    unsigned mask101 = ReloadMask101','    const bool adjacent56'),
    'depth': part('vk_scheduler.cpp','    const bool read_only125','    if (keep_depth157)'),
    'start': part('gow129_record.inc','static const bool group157','// Signed current-to-previous'),
    'ready': part('gow129_record.inc','if (steady157) {\n    const vk::MemoryBarrier2 ready','mark109(130'),
}
with tempfile.TemporaryDirectory() as tmp:
    d = Path(tmp)
    for name, text in pieces.items():
        (d / (name+'.inc')).write_text(text)
    subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-I',root,'-I',d,
                    Path(__file__).with_name('test.cpp'),'-o',d/'check'],check=True)
    flags = ['DEPTH','TRANSFER','COMPUTE']
    for mask in range(0,16,2):
        env = {k:v for k,v in os.environ.items() if not k.startswith('GOW157_')}
        env['GOW3_ANDROID_PORT']='1'
        for bit,flag in enumerate(flags, 1):
            if not mask & (1<<bit):
                env['GOW157_NO_'+flag]='1'
        subprocess.run([d/'check', str(mask)],env=env,check=True)
