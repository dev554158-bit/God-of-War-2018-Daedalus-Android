// SPDX-License-Identifier: GPL-2.0-or-later
// Untimed safety checks run with the same extracted functions as the replay.
static void guards153(){
    for(unsigned page:{0u,63u,64u,127u,128u,191u,192u,255u}){
        Bits153 writable,gpu;
        writable.SetRange(64,192);
        writable.UnsetRange(page,page+1);
        gpu.Set(page<128?255:0);
        u8 prev=0;
        auto full=expand153(page,writable,gpu,prev,true);
        auto trim=expand153(page,writable,gpu,prev,true);
        assert(trim.Get(page));
        for(int i=0;i<256;++i){
            assert(full.Get(i)==!gpu.Get(i));
            assert(!trim.Get(i)||full.Get(i));
            assert(trim.Get(i)||!writable.Get(i));
        }
    }
    Bits153 w;w.SetRange(64,192);
    u8 prev=0;
    assert(expand153(0,w,{},prev,true).Get(255));
    assert(!expand153(0,w,{},prev,true).Get(255));
    assert(expand153(255,w,{},prev,true).Get(0));
    for(int i=0;i<16;++i)assert(expand153(0,w,{},prev,true).Get(255));
    assert(expand153(0,w,{},prev,true).Get(255));
    assert(!expand153(0,w,{},prev,true).Get(255));
    assert(expand153(0,w,{},prev,false).Get(255));
    assert(expand153(0,{},{},prev,true).Get(255)); // dense
    auto& a=stream153;
    mode153=63;
    for(auto n:{2_MB-4096,2_MB,2_MB+4096,4_MB,4_MB+4096}){
        auto before=Gow140::split153.load();
        memset(a.dst,0,n+1);
        a.block(0,n);
        Gow3Copy::WaitAsync();
        assert(!memcmp(a.src,a.dst,n) && a.dst[n]==0);
        assert(Gow140::split153==before+(n>=2_MB && n<=4_MB));
    }
    // Unaligned noncoherent staging and disjoint guest spans take the
    // legacy group path. Do not touch an inaccessible gap.
    auto before=Gow140::split153.load();
    a.buf.is_coherent=false;
    Stream153::Span one{0,(u64)a.src,2_MB};
    a.upload({&one,1},2_MB,{a.dst+1,1,&a.buf});
    Gow3Copy::WaitAsync();
    assert(!memcmp(a.src,a.dst+1,2_MB) && Gow140::split153==before);
    a.buf.is_coherent=true;
    a.protect(1_MB,1_MB,PROT_NONE);
    Stream153::Span holes[]={{0,(u64)a.src,1_MB},{1_MB,(u64)a.src+2_MB,1_MB}};
    a.upload(holes,2_MB,{a.dst,0,&a.buf});
    Gow3Copy::WaitAsync();
    assert(!memcmp(a.src,a.dst,1_MB)&&!memcmp(a.src+2_MB,a.dst+1_MB,1_MB));
    assert(Gow140::split153==before);
    a.protect(1_MB,1_MB,PROT_READ|PROT_WRITE);
    for(int why=0;why<6;++why){
        bool release=false;
        atomic<bool> go=false;
        a.host_copies_issued=why==1;
        a.deferred=why==2;
        if(why==3)Gow3Copy::Async([&]{while(!go.load())this_thread::yield();});
        int count=why==4?9:1;
        u64 n=why==5?16385:1024;
        for(int i=0;i<count;++i)
            a.guest_batch.push_back({Stream153::RunGuestCopy,&a,(u64)a.src+i*n,(u64)a.dst+i*n,n,0});
        a.guest_bytes=n*count;
        auto prior=Gow140::tails153.load();
        a.FlushSubmit153();
        go=true;
        Gow3Copy::AfterCopies([&]{release=true;});
        Gow3Copy::WaitAsync();
        assert(release && !a.guest_bytes && a.guest_batch.empty());
        assert(Gow140::tails153==prior+(why==0));
        assert(!memcmp(a.src,a.dst,n*count));
    }
}
