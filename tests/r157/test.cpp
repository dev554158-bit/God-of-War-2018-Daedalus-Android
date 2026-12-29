// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <array>
using u32=unsigned;
namespace vk {
enum class ImageLayout { eDepthReadOnlyStencilAttachmentOptimal, General, Writable, eDepthStencilReadOnlyOptimal, eDepthReadOnlyOptimal };
enum class AttachmentStoreOp { eStore, eNone };
struct MemoryBarrier2 { unsigned srcStageMask, srcAccessMask, dstStageMask, dstAccessMask; };
struct Image { unsigned id, dstStageMask; };
struct Dependency {
    unsigned memoryBarrierCount{};
    const MemoryBarrier2* pMemoryBarriers{};
    unsigned imageMemoryBarrierCount{};
    const Image* pImageMemoryBarriers{};
};
}
constexpr int VK_API_VERSION_1_3=13;
struct Command {
    unsigned calls{}, entries{}, grouped{};
    void pipelineBarrier2(vk::Dependency dep) {
        assert(calls<2);
        entries+=dep.memoryBarrierCount+dep.imageMemoryBarrierCount;
        if (dep.memoryBarrierCount) {
            ++grouped;
            const auto& b=*dep.pMemoryBarriers;
            assert(b.srcStageMask==4 && b.dstStageMask==4);
            assert(b.srcAccessMask==2 && b.dstAccessMask==(calls?1u:3u));
            assert(dep.imageMemoryBarrierCount==(calls?0u:1u));
            if (!calls) assert(dep.pImageMemoryBarriers->id==11 && dep.pImageMemoryBarriers->dstStageMask==4);
        } else {
            assert(dep.imageMemoryBarrierCount==(calls?2u:6u));
            if (!calls) {
                assert(dep.pImageMemoryBarriers[0].id==10 && dep.pImageMemoryBarriers[1].id==11);
                assert(dep.pImageMemoryBarriers[4].id!=dep.pImageMemoryBarriers[5].id);
            }
        }
        ++calls;
    }
};
unsigned computeTest(unsigned flags,unsigned mask) {
    struct State { bool started; } g{bool(flags&1)};
    bool rgbLayout=flags&2, general=true, capture112=flags&4, packed112=flags&8;
    unsigned prev=flags&16?3:2, next=5-prev;
    constexpr unsigned rd=1,wr=2,compute=4;
    const std::array transitions109{vk::Image{10,8},vk::Image{11,8}};
    auto sync=[](unsigned id,bool,bool){return vk::Image{id,4};};
    Command cmd;
#include "start.inc"
#include "ready.inc"
    const bool group=(mask&8) && (flags&15)==11;
    assert(cmd.calls==2 && cmd.grouped==(group?2u:0u) && cmd.entries==(group?3u:8u));
    return cmd.entries;
}
unsigned transferTest(unsigned flags,unsigned mask) {
    struct Frame { bool is_hdr,transfer_src157; } slot{bool(flags&2),true};
    Frame* frame=&slot;
    struct Display { bool capture106; } display{bool(flags&8)};
    bool native_android=flags&1,frame_dump=flags&4,spatial=flags&16;
#include "present.inc"
#include "count.inc"
    assert(frame->transfer_src157==((mask&4) && flags==1));
    assert(count157==(frame->transfer_src157?1u:2u));
    return count157*2;
}
struct Attachment {
    bool has_depth{},has_stencil{},depth_clear{},stencil_clear{};
    vk::ImageLayout image_layout{};
    unsigned image_view{};
    bool is_clear{};
};
struct RenderState {
    Attachment depth_stencil_attachment;
    unsigned num_color_attachments{};
    Attachment color_attachments[1]{};
};
#include "reload.inc"
bool depthTest(unsigned flags,unsigned mask) {
    struct Device { int api; int ApiVersion() const{return api;} } instance{flags&16?13:12};
    Attachment db{bool(flags&1),bool(flags&2),bool(flags&4),bool(flags&8),vk::ImageLayout(flags>>5),7};
    bool read_only_scope157=false;
#include "depth.inc"
    assert(keep_depth157==((mask&2)&&flags==19));
    const bool ro=(mask&2) && ((flags==113)||(flags==115)||(flags==145));
    assert(read_only_scope157==ro);
    for (unsigned j=0;j<128;++j) {
        RenderState render_state{db};
        render_state.num_color_attachments=1;
        render_state.color_attachments[0].image_view=1;
        // CanContinue may replace the last draw state and lose the clear flag.
        render_state.depth_stencil_attachment.depth_clear=false;
        render_state.depth_stencil_attachment.stencil_clear=false;
        auto new_state=render_state;
        bool is_rendering=j&1;
        if (j&2) new_state.depth_stencil_attachment.depth_clear=true;
        if (j&4) new_state.depth_stencil_attachment.stencil_clear=true;
        if (j&8) new_state.depth_stencil_attachment.has_stencil=!db.has_stencil;
        if (j&16) new_state.depth_stencil_attachment.image_view=3;
        if (j&32) new_state.depth_stencil_attachment.image_layout=vk::ImageLayout::General;
        if (j&64) new_state.color_attachments[0].is_clear=true;
        const auto initial=ReloadMask101(render_state,new_state);
#include "skip.inc"
        assert(mask101==((ro && (j&63)==1)?(initial&1u):initial));
        assert(bool(mask101&1)==!(j&64));
    }
    return keep_depth157;
}
int main(int,char** argv){
    unsigned mask=std::atoi(argv[1]);
    for(unsigned f=0;f<160;++f) {
        depthTest(f,mask);
        if(f<32){transferTest(f,mask);computeTest(f,mask);}
    }
    std::printf("mask %u, steady dependencies %u, mixed depth store %d\n",mask,
        transferTest(1,mask)+computeTest(11,mask),!depthTest(19,mask));
}
