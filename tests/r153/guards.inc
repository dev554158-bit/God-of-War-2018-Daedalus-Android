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
    // All four 64 KiB bands of either outer word. A GPU-owned page
    // inside the band must remain excluded, including on a later fallback.
    mode153=511;
    for(unsigned base:{0u,16u,32u,48u,192u,208u,224u,240u}){
        Bits153 gpu;
        gpu.Set(base+5);
        u8 last=0,history=0;
        for(int j=0;j<2;++j)expand153(base,w,gpu,last,true,&history);
        auto fine=expand153(base,w,gpu,last,true,&history);
        for(unsigned i=0;i<256;++i){
            const bool added=i>=base && i<base+16 && i!=base+5;
            assert(fine.Get(i)==(w.Get(i)||added));
        }
        auto shifted=expand153(base^16u,fine,gpu,last,true,&history);
        assert(last==20 && !shifted.Get(base+5) && shifted.CountClear122(0,256)==1);
        for(int k=0;k<16;++k)
            assert(expand153(base,w,gpu,last,true,&history).CountClear122(0,256)==1);
    }
    // Dense regions and partially writable gaps must not select the fine path.
    for(bool dense:{false,true}){
        Bits153 gap;
        if(!dense)gap.SetRange(65,192);
        u8 last=0,history=0;
        for(int j=0;j<4;++j)assert(expand153(0,gap,{},last,true,&history).Get(63));
    }

    // Split disjoint spans at their own origins with an inaccessible gap.
    auto beforeBurst=Gow140::busy154.load();
    a.protect(2_MB,1_MB,PROT_NONE);
    Stream153::Span separated[]={{0,(u64)a.src,2_MB},{2_MB,(u64)a.src+3_MB,2_MB}};
    memset(a.dst,0,4_MB);
    a.upload(separated,4_MB,{a.dst,0,&a.buf});
    bool copied=false;
    Gow3Copy::AfterCopies([&]{
        assert(!memcmp(a.src,a.dst,2_MB)&&!memcmp(a.src+3_MB,a.dst+2_MB,2_MB));
        copied=true;
    });
    Gow3Copy::WaitAsync();
    assert(copied && Gow140::busy154==beforeBurst+4_MB);
    a.protect(2_MB,1_MB,PROT_READ|PROT_WRITE);
    // R121's wide band must keep its policy, including mixed lengths.
    Stream153::Span wide[]={{0,(u64)a.src,3_MB},{3_MB,(u64)a.src+3_MB,5_MB}};
    memset(a.dst,0,8_MB);
    a.upload(wide,8_MB,{a.dst,0,&a.buf});
    Gow3Copy::WaitAsync();
    assert(!memcmp(a.dst,a.src,8_MB) && Gow140::busy154==beforeBurst+4_MB);

    // Only a ready recorder and an idle pool permit extending the local tail.
    for(unsigned why=0;why<6;++why){
        a.host_copies_done=0;
        a.host_copies_issued=why==2;
        a.deferred=why==3;
        const auto n=why==0?65537u:why==1?196608u:why==4?196609u:131072u;
        const int count=why==5?9:1;
        a.guest_bytes=0;
        memset(a.dst,0,n);
        for(int i=0;i<count;++i){
            const auto off=i*n/count;
            const auto len=(i+1)*n/count-off;
            a.guest_batch.push_back({Stream153::RunGuestCopy,&a,(u64)a.src+off,(u64)a.dst+off,len,0});
            a.guest_bytes+=len;
        }
        const auto prevBytes=Gow140::middle154.load();
        auto prevJoins=Gow140::stage152.copyJoins;
        a.NewJoin();
        assert(Gow140::stage152.copyJoins==prevJoins+1);
        assert(!memcmp(a.dst,a.src,n)&&a.guest_batch.empty()&&Gow3Copy::Idle());
        assert(Gow140::middle154==prevBytes+(why<=1?n:0));
    }
    a.deferred=false;
    a.host_copies_done=a.host_copies_issued=0;
}
