// SPDX-License-Identifier: GPL-2.0-or-later
    assert(count==15 && initial==1);
    setenv("GOW109_SURFACES","1",1);
    setenv("GOW3_COPY_THREADS","2",1);
    unsetenv("GOW121_LEGACY_UPLOAD");
    stream153.init();
    guards153();
    if(getenv("GOW153_GUARDS_ONLY")) return 0;
    cout<<"profile,rep,mode,ns,cpu,wait,protect,tail,bytes,calls,pages,faults,chains,skipped,splits\n";
    r.eligible=3;
    for(int profile:{0,1,2,3,4}){
        for(int rep=-2;rep<21;++rep){
            // 0=R150, 7=through R152. Test alone, then cumulative.
            vector<int> modes{0,3,7,8,16,32,15,23,39,31,63};
            if(profile>=2)modes={0,7,23,63};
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
                    <<','<<a.pages<<','<<a.faults<<','<<r.release152.issued<<','<<w151.skipped<<','<<Gow140::split153<<'\n';
            }
        }
    }
    return 0;
