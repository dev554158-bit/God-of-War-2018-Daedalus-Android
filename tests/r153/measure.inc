// SPDX-License-Identifier: GPL-2.0-or-later
    assert(count==15 && initial==1);
    setenv("GOW109_SURFACES","1",1);
    setenv("GOW3_COPY_THREADS","2",1);
    unsetenv("GOW121_LEGACY_UPLOAD");
    stream153.init();
    guards153();
    if(getenv("GOW153_GUARDS_ONLY")) return 0;
    cout<<"profile,rep,mode,ns,cpu,wait,protect,tail,bytes,calls,pages,faults,chains,skipped,splits,burst,fine,joinNs,signalNs,returnNs,fenceNs,middleBytes\n";
    r.eligible=3;
    for(int profile:{1,0,5,6,7,3,2,4,8}){
        if(getenv("GOW154_JOINS_ONLY") && profile!=6 && profile!=7)continue;
        for(int rep=-2;rep<31;++rep){
            // 0=R150, 63=R153, bit 64=busy uploads, bit 128=local bands.
            // Profile 5 sends the large spans as two multi-range requests.
            vector<int> modes{0,63,127,191,511};
            if(profile>=2 && profile<=4)modes={0,63,511};
            // Bit 256 tests the actual WaitHostCopies at idle fences.
            if(profile==8)modes={0,63,511};
            else if(profile>=6)modes={0,63,319,511};
            shuffle(modes.begin(),modes.end(),rng);
            u64 expected=0;
            for(int m:modes){
                auto& a=stream153;
                a.reset(profile,m);
                r.finished=false;r.mode=m;r.cases=0;
                r.seq=r.done=r.hash=r.producer=0;
                r.serial=r.issued=r.writes=r.irqs=r.digest=0;
                r.flow143={};r.pending_fences.clear();r.release152={};
                r.push();r.DrainDrawPipe(2);
                w151={};w145={};
                r.add(1,r.frame(8,count,initial));r.add(2,r.peer());
                const auto c=process153();const auto t=Gow140::Now();
                r.run(true);
                Gow3Copy::WaitAsync();
                auto dt=Gow140::Now()-t;auto dc=process153()-c;
                a.verify();
                assert(!r.num_submits && r.cases==count && r.done==count+1+r.conflicts);
                assert(r.issued==3*r.conflicts && r.writes==r.issued && r.irqs==r.issued);
                if(!expected)expected=r.hash^r.producer^r.digest;
                assert(expected && expected==(r.hash^r.producer^r.digest));
                if(rep>=0)cout<<profile<<','<<rep<<','<<m<<','<<dt<<','<<dc<<','<<a.waited
                    <<','<<a.protectedNs<<','<<a.ready<<','<<a.bytes<<','<<a.calls
                    <<','<<a.pages<<','<<a.faults<<','<<r.release152.issued<<','<<w151.skipped<<','<<Gow140::split153
                    <<','<<Gow140::busy154<<','<<Gow140::fine154
                    <<','<<a.untilJoin<<','<<a.untilSignal<<','<<a.untilReturn<<','<<a.fenceNs<<','<<Gow140::middle154<<'\n';
            }
        }
    }
    return 0;
