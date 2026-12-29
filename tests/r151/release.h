// SPDX-License-Identifier: GPL-2.0-or-later
enum class DataSelect{Data64};
struct PM4CmdReleaseMem{
    VAddr address;
    Val<DataSelect> data_sel;
    template<class T>T Address()const{return address;}
};
struct Label152 { u64 number,address; };
static void check152(){
    Release152 chain;
    Flow143 guard;
    auto notDone=[](u64){return false;};
    deque<Pending> p{{true,1,4096,8,16,true,0},{true,1,8192,8,32,true,16}};
    auto accept=[&]{return chain.CanAppend(p,1,4096,8,32,guard,notDone);};
    assert(accept());
    p[0].release=false;assert(!accept());p[0].release=true;
    p[0].source_queue=2;assert(!accept());p[0].source_queue=1;
    p[0].num_bytes=4;p[0].address=4100;assert(!accept());
    p[0].num_bytes=8;p[0].address=4096;
    p[1].before140=24;assert(!accept());p[1].before140=16;
    guard.Published(8192,8,32);assert(!accept());
    guard.Published(4096,8,32);assert(accept());
    p.push_back({true,1,4096,8,48,true,32});
    assert(chain.CanAppend(p,1,4096,8,48,guard,notDone));
    p.push_back({true,1,4096,8,64,true,48});
    assert(!chain.CanAppend(p,1,4096,8,64,guard,notDone));
    guard.Published(4096,8,64);
    assert(guard.Hazard(4100,[](u64 pos){return pos<=48;}));
    assert(!guard.Hazard(4096,[](u64 pos){return pos<=64;}));
}
