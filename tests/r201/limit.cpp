#include "gow180_plan.h"
#include "gow196_resume.h"
#include <cassert>
#include <sstream>
using namespace Gow180;
int main(){
    Sources sources;
    auto hash=[](const Bytes& b){ return Read(b,8)*10000+Read(b,32); };
    auto row=[&](Id p,Id v){
        Bytes b(1612);
        b[0]=13;
        std::memcpy(b.data()+8,&p,8);
        std::memcpy(b.data()+32,&v,8);
        sources.Add(hash(b),b);
        return hash(b);
    };
    auto a=row(1,1);
    std::stringstream legacy;
    for (Id i=0;i<430;++i) {
        auto left=row(i+2,1);
        for (Id j=0;j<430;++j) {
            auto right=row(1,j+2);
            Id path[]={left,a,right};
            legacy.write(reinterpret_cast<char*>(path),24);
        }
    }
    auto stop=[] {return false;};
    auto reject=[](auto&,auto&){return false;};
    auto selected=sources.Select(legacy,hash,stop,reject);
    assert(selected.size()==183500);
    assert(hash(selected.back().build())==(2+183499/430)*10000+2+183499%430);
    legacy.clear(); legacy.seekg(0);
    assert(sources.Select(legacy,hash,[]{return true;},reject).empty());
    auto data=selected.front().build();
    auto tag=Gow196::Progress::Stable(data);
    data[360]=80;
    assert(tag==Gow196::Progress::Stable(data));
    data[872]=1;
    assert(tag!=Gow196::Progress::Stable(data));
    data[872]=0; data[1606]=1;
    assert(tag!=Gow196::Progress::Stable(data));
    Gow196::Progress progress;
    progress.enabled=true;
    progress.prior.insert(Gow196::Checksum(data));
    assert(progress.ReuseBlob(Gow196::Progress::Stable(data),data));
    assert(progress.done.size()==1);
    // Feed the ranked WAD format directly, without any historical paths.
    Sources wad;
    for (Id i=1;i<=430;++i) {
        for (auto key:{row(i,500),row(500,i)}) wad.Add(key,sources.rows.at(key));
    }
    std::stringstream wire;
    wire.write("GOW201V1",8);
    std::uint32_t header[]={1,183500};
    wire.write(reinterpret_cast<char*>(header),8);
    std::array<char,304> state{};
    wire.write(state.data(),state.size());
    unsigned zero=0;
    for (unsigned i=0;i<183500;i++) {
        Id key[]={1+i/430,1+i%430};
        wire.write(reinterpret_cast<char*>(key),16);
        wire.write(reinterpret_cast<char*>(&zero),4);
    }
    auto load=[](Id id,Bytes& b) {
        b.resize(316);
        b[0]=12; b[4]=142;
        std::memcpy(b.data()+8,&id,8);
        b[40]=id>=501;
    };
    // Use disjoint PS and VS namespaces like real shader records.
    Sources separate;
    for (const auto& [key,b]:wad.rows) {
        auto copy=b;
        Id vs=Read(b,32)+500;
        std::memcpy(copy.data()+32,&vs,8);
        separate.Add(hash(copy),copy);
    }
    auto blob=wire.str();
    for (unsigned i=0;i<183500;i++) {
        Id vs=501+i%430;
        std::memcpy(blob.data()+320+i*20+8,&vs,8);
    }
    Gow180::Interfaces modes;
    auto verify=[&](const auto& p,const auto& v){return modes.compatible(p,v,142,load);};
    std::stringstream direct(blob);
    auto result=separate.Select(direct,hash,stop,verify);
    assert(result.size()==183500);
    assert(Read(result.back().build(),32)==501+183499%430);
    auto other=[](Id id,Bytes& b){
        b.resize(316); b[0]=12; b[4]=142;
        std::memcpy(b.data()+8,&id,8);
        b[40]=id>=501;
        if(id==500) b[50]=1;
    };
    Gow180::Interfaces mismatch;
    assert(!mismatch.compatible(*result.front().a,*result.front().c,142,other));
    std::stringstream bad("GOW201V1");
    assert(sources.Select(bad,hash,stop,reject).empty());
}
