"""Compile the actual acquisition path against a deterministic fence device."""
import subprocess as sp, sys, tempfile
from pathlib import Path
source = (Path(sys.argv[1])/'candidate/gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp').read_text()
timeline='void Presenter::WaitFrame156(' in source
start = source.index('Frame* Presenter::GetRenderFrame(')
body = source[start:source.index('\n}', start)+2]
host = r'''
#include <bits/stdc++.h>
using namespace std;
using u64=unsigned long long;
#define LOG_DEBUG(...)
#define ASSERT_MSG(x,...) assert(x)
namespace Gow140 {
u64 Now(){return 1;}
[[noreturn]] void Stop(const char*,int code,u64,int){throw code;}
}
namespace vk {
enum class Result{eSuccess,eNotReady,eTimeout,eErrorDeviceLost};
struct Device {
    inline static unsigned probes[3],waits;
    inline static Result states[3];
    Result getFenceStatus(unsigned n)const{++probes[n];return states[n];}
    Result waitForFences(unsigned n,bool,u64)const{
        assert(n==0);
        if(++waits==1)return Result::eTimeout;
        if(states[n]==Result::eErrorDeviceLost)return states[n];
        return states[n]=Result::eSuccess;
    }
};
}
struct Frame {
    int id,present_done,width=1280,height=720;
    bool is_hdr=false;
    u64 generation145{},ready_tick{},blit145{},returned145{},recycle156{};
};
struct Presenter {
    struct {vk::Device GetDevice(){return {};}} instance;
    struct {bool GetHDR(){return false;}} swapchain;
    int expected_frame_width=1280,expected_frame_height=720;
    mutex free_mutex;condition_variable free_cv;
    deque<Frame*> free_queue;
    Frame* last_submit_frame{};
    void RecreateFrame(Frame*,int,int){abort();}
    Frame* GetRenderFrame();
};
'''
checks = r'''
int main(){
    using D=vk::Device;using R=vk::Result;
    setenv("GOW145_PROBE","1",1);unsetenv("GOW145_NO_PROBE");
    for(unsigned mask=0;mask<32;++mask){
        Presenter p;Frame a{0,0},b{1,1},c{2,2};
        p.free_queue={&a,&b,&c};p.last_submit_frame=&c;
        if(mask&4)b.width=960;
        if(mask&8)b.is_hdr=true;
        fill_n(D::probes,3,0u);D::waits=0;
        D::states[0]=mask&16?R::eErrorDeviceLost:mask&1?R::eSuccess:R::eNotReady;
        D::states[1]=mask&2?R::eSuccess:R::eNotReady;
        try{
            assert(p.GetRenderFrame()==&a);
            assert(!(mask&16)&&D::waits==2&&a.generation145==1);
            assert(D::states[0]==R::eSuccess);
        }catch(int code){assert(mask&16);assert(code==int(R::eErrorDeviceLost)&&!a.generation145);}
        assert(p.free_queue.size()==2 && p.free_queue[0]==&b && p.free_queue[1]==&c);
        assert(!D::probes[2] && D::probes[1]==unsigned(!(mask&29)));
        assert(!b.generation145&&!c.generation145);
    }
}
'''
if timeline:
    start=source.index('void Presenter::WaitFrame156(')
    body=source[start:source.index('\n}',source.index('Frame* Presenter::GetRenderFrame('))+2]
    submit=source[source.index('    if (late156) {'):source.index('    const auto before145 =')]
    host=host.replace('    Frame* GetRenderFrame();',r'''
    struct Timeline {
        u64 waited{},known{};
        bool IsFree(u64 t){return known>=t;}
        void Wait(u64 t){waited=t;}
        int Handle(){return 88;}
        Timeline* GetWorkSemaphore(){return this;}
    } present_scheduler;
    struct Info {int id{};u64 tick{};void AddWait(int h,u64 t){assert(!tick);id=h;tick=t;}};
    Frame* GetRenderFrame(bool* =nullptr);
    void WaitFrame156(Frame*);
    void finish(bool late156,Frame* frame,Info& info,bool pair156=true){
''' +submit+'    }')
    checks=checks.rstrip()[:-1]+r'''
    for(unsigned m=0;m<64;++m) {
        Presenter p;Frame a{0,0},b{1,1};
        a.generation145=m&1?0:1;
        a.recycle156=123;
        p.free_queue={&a,&b};p.last_submit_frame=m&2?&a:&b;
        if(m&4)a.width=960;
        if(m&8)a.is_hdr=true;
        D::waits=0;D::probes[0]=0;
        bool deferred=false;
        assert(p.GetRenderFrame(m&16?nullptr:&deferred)==&a);
        assert(deferred==!(m&31));
        assert(!D::waits && !D::probes[0]);
        assert(p.present_scheduler.waited==(deferred?0:123));
        p.present_scheduler.known=m&32?123:122;
        Presenter::Info info;
        p.finish(deferred,&a,info);
        if(deferred && !(m&32))assert(info.tick==123 && info.id==88);
        else assert(!info.tick);
    }
}
'''
    host=host.replace('RecreateFrame(Frame*,int,int){abort();}', 'RecreateFrame(Frame*,int,int){assert(present_scheduler.waited==123);}')
    assert 'WaitFrame156(frame);' in source.split('Frame* Presenter::PrepareLastFrame()')[1].split('auto& scheduler')[0]
    assert 'present_scheduler.Flush(completion);\n        frame->recycle156 = 0;' in source
    assert 'scheduler.Flush(info);\n    frame->recycle156 = recycle ? blit_tick : 0;' in source
    assert 'if (!recycle) info.AddSignal(frame->present_done);' in source
    print('R156 timeline, replay, resize, HDR and dependency tests passed')
with tempfile.TemporaryDirectory() as tmp:
    cpp=Path(tmp)/'test.cpp'
    cpp.write_text(host+body+checks)
    sp.run(['g++','-std=c++20','-pthread',cpp,'-o',cpp.with_suffix('')],check=True)
    result=sp.run([cpp.with_suffix('')],check=True,timeout=10,capture_output=True)
    assert b'alternate=1' in result.stderr and b'alternate=0' in result.stderr
print('R145 acquisition, timeout retry, busy head, extent/HDR, replay ownership and terminal errors passed')
