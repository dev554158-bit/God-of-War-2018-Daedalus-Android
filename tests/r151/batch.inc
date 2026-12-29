// SPDX-License-Identifier: GPL-2.0-or-later
    static constexpr unsigned conflicts=6;
    unsigned eligible{};
    u64 serial{},issued{},writes{},irqs{},digest{};
    Gate141 gate141;
    Release152 release152;
    bool CanQueueLabel(const PM4CmdReleaseMem&){return true;}
    void write(Label152 value){
        assert(value.number==++writes);
        digest=mix(digest^value.number^value.address,50);
        ++irqs;
    }
    void label(u64 addr,unsigned queue){
        PM4CmdReleaseMem packet{addr,{}};
        const void* header=&packet;
        const unsigned vqid=queue;
        const Label152 value{++issued,addr};
        bool queued_label=false,paired143=false,chained152=false;
        [[maybe_unused]] bool prefix156=false;
        if(!pipe.Idle()){
            if(mode&4){
#include "gate151.inc"
            }else{
#include "gate150.inc"
            }
        }
        if(!queued_label){
            pipe.Drain(1,false,18);
            ++serial;
            write(value);
            return;
        }
        auto before=pipe.Head();
        memcpy(pipe.Begin(sizeof value),&value,sizeof value);
        pipe.Commit(sizeof value);
        while(!pending_fences.empty()&&pipe.Reached(pending_fences.front().position))
            pending_fences.pop_front();
        pending_fences.push_back({true,vqid,addr,8,pipe.Head(),true,before});
        if(chained152)++release152.issued;
        if(paired143)flow143.Published(addr,8,pipe.Head());
    }
    void batch(unsigned index){
        push();
        label(4096,1);
        label(8192,1);
        label(4096,index<eligible?1:2);
        // Identical decode work on both paths before the first dependent read.
        if(eligible!=7)producer^=mix(seq+30000,26000);
        if(flow143.Hazard(4100,[this](u64 pos){return pipe.Reached(pos);}))
            DrainDrawPipe(2);
        // A producer may already have retired the first label. The last
        // one then follows the normal (non-aliasing) pending-fence path.
        DrainDrawPipe(2);
        assert(writes==issued && irqs==issued);
        if(eligible==7)producer^=mix(seq+30000,26000);
        pending_fences.clear();
    }
