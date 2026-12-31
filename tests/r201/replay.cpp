// Host replay of the same planner. Inputs are private fixtures, not part of git.
#include "gow180_plan.h"
#include "gow196_resume.h"
#include <iostream>
#include <cassert>
extern "C" unsigned long long XXH3_64bits(const void*,std::size_t);
int main(int argc,char** argv) {
    if (argc!=3) return 2;
    auto hash=[](const Gow180::Bytes& b){return XXH3_64bits(b.data()+8,352);};
    Gow180::Sources sources;
    Gow180::Bytes record(1612);
    while (std::cin.read(reinterpret_cast<char*>(record.data()),1612))
        sources.Add(hash(record),record);
    std::ifstream plan(argv[1],std::ios::binary);
    Gow180::Interfaces layouts;
    auto load=[&](Gow180::Id id,Gow180::Bytes& data){
        char name[64];
        std::snprintf(name,sizeof(name),"/0x%016llx.meta",(unsigned long long)id);
        std::ifstream meta(std::string(argv[2])+name,std::ios::binary);
        data.assign(std::istreambuf_iterator<char>(meta),{});
    };
    auto pairs=sources.Select(plan,hash,[]{return false;},[&](const auto& a,const auto& c){
        return layouts.compatible(a,c,142,load);
    },[&](const auto& f,const auto& c){
        return layouts.accepts(f,c,142,load);
    });
    assert(pairs.size()<=183500);
    if (std::getenv("GOW203_HOST_GROUP")) {
        Gow180::Group203(pairs);
        Gow180::Replay203 memo;
        unsigned calls=0,reused=0;
        for (auto pair:pairs) if (pair.fragment) {
            auto data=pair.build();
            memo.prepare(pair.fragment->id,data,reused,[&]{ ++calls; return true; });
        }
        std::cerr<<"host groups="<<calls<<" shared="<<reused<<"\n";
    }
    for (auto pair:pairs) {
        auto data=pair.build();
        std::cout.write(reinterpret_cast<const char*>(data.data()),data.size());
    }
}
