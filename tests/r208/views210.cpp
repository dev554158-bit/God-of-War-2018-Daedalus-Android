#include <cassert>
#include <iostream>
#include <random>
#include <vector>
#include "gow210_views.h"
struct Entry {
    std::array<uint64_t,4> sharp{};
    unsigned flags{},found_id{},found_generation{};
    struct {unsigned image_id{},view_id{};} view_memo;
};
struct Resource {
    bool is_written{},is_depth{},is_array{},needs_native{};
    struct {unsigned count{};} table;
    unsigned mip_fallback_mode{};
};
int main(){
    Gow210::ProbeBudget budget;
    for(unsigned i=0;i<32;++i){assert(budget.allow());budget.finish(false);}
    for(unsigned i=0;i<224;++i)assert(!budget.allow());
    for(unsigned i=0;i<256;++i){assert(budget.allow());budget.finish(true);}
    std::mt19937_64 rng(42);
    unsigned total=0,vertex,slots,checks=0,layouts=0,locks=0,batches=0;
    while(std::cin>>vertex>>slots){
        ++total; unsigned n=0;
        std::array<unsigned,2> samplers{};
        while(slots--){
            unsigned code;assert(std::cin>>code);
            if(code==4098)++n;
            if(code%256==0)++samplers[code/256==16];
        }
        for(auto count:samplers){locks+=count;batches+=count!=0;}
        if(n<2 || n>16)continue;
        ++layouts;
        std::array<Entry,64> bank{};
        std::vector<Resource> res(n);
        std::vector<std::array<uint64_t,4>> images(n);
        std::vector<uint64_t> hashes(n);
        for(unsigned i=0;i<n;++i){
            hashes[i]=i;
            auto& e=bank[2*i+i%2];
            for(auto& v:e.sharp)v=rng();
            images[i]=e.sharp;
            e.found_generation=33;
            e.found_id=i+1;
            e.view_memo={i+1,i+5};
            res[i].needs_native=i%2;
            e.flags=(i%2)<<3;
        }
        for(unsigned k=0;k<100;k++){
            const unsigned i=rng()%n;
            auto& e=bank[2*i+i%2];
            auto saved=e;auto r=res[i];
            const unsigned mode=k%10;
            switch(mode){
            case 0:break;
            case 1:e.found_generation--;break;
            case 2:e.sharp[rng()%4]^=1;break;
            case 3:e.view_memo.image_id++;break;
            case 4:e.view_memo.view_id=0;break;
            case 5:e.flags^=8;break;
            case 6:res[i].is_written=true;break;
            case 7:res[i].table.count=2;break;
            case 8:res[i].mip_fallback_mode=1;break;
            }
            unsigned count=0;
            bool ok=Gow210::Gather(bank,images.data(),res,hashes.data(),33,
                [&](unsigned idx,const auto& found){
                    assert(idx==count++ && found.view_memo.view_id==idx+5);
                    return mode!=9 || i!=idx;
                });
            assert(ok==(mode==0) && (!ok || count==n));
            e=saved;res[i]=r;++checks;
        }
    }
    assert(checks && locks>=batches);
    std::cout<<layouts<<" layouts, "<<checks<<" checks, "<<total<<" layouts for sampler locks "<<locks<<" -> "<<batches<<"\n";
}
