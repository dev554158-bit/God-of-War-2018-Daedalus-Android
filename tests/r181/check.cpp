#include "gow181_incremental.h"
#include "gow180_plan.h"
#include "gow165_cache.h"
#include <cassert>
#include <memory>
struct Info { unsigned flags; };
struct Result { int result; std::unique_ptr<int> handle; };
int main(int argc,char** argv) {
    assert(argc==2);
    using namespace Gow181;
    for (int status : {0,1,-4}) {
        enabled=true;
        int count=0,reset=0;
        auto run=Missing(Info{2},1u,1,[&](Info info){
            ++count;
            assert(info.flags==(count==1 ? 3u : 2u));
            return Result{count==1?status:0,std::make_unique<int>(count)};
        },[&]{++reset;});
        assert(count==1+(status==1) && reset==int(status==1) && *run.handle==count);
        assert(run.result==(status==1?0:status));
    }
    assert(reused==1 && required==1 && errors==1);
    enabled=false;
    Missing(Info{2},1u,1,[](Info info){assert(info.flags==2);return Result{};},[]{assert(false);});
    Gow180::Bytes a(1612);
    a[0]=13;
    for (auto [start,end] : {std::pair{360,872}, {880,1264}, {1272,1528}}) {
        auto b=a;b[start]=1;
        assert(Gow180::Same181(a,b));
        b[end]=1;
        assert(!Gow180::Same181(a,b));
        auto c=a;c[end]=1;
        assert(!Gow180::Same181(b,c));
        c[start]=1;assert(Gow180::Same181(b,c));
        c[end]=b[end]=33;assert(!Gow180::Same181(b,c));
    }
    for(int pos:{56,359,1536,1539,1544,1568,1599}) {
        auto b=a;b[pos]=1;assert(!Gow180::Same181(a,b));
    }
    auto b=a;b[1540]=1;assert(Gow180::Same181(a,b));
    namespace fs=std::filesystem;
    namespace D=Vulkan::DriverCacheFile;
    auto root=fs::path(argv[1]),dir=root/"driver-v1"/"id";
    fs::create_directories(dir);
    unsigned profile=7;
    std::ofstream(root/"profile.bin",std::ios::binary).write(reinterpret_cast<const char*>(&profile),4);
    D::Identity id{1,2,3,{}};
    std::vector<std::uint8_t> blob(64);
    blob[0]=32;blob[4]=1;blob[8]=1;blob[12]=2;
    assert(D::Save(dir/"0.bin",blob,id));
    assert(Gow165::Played181(dir,id,8u).empty());
    auto wrong=id;wrong.driver=9;
    assert(Gow165::Played181(dir,wrong,profile).empty());
    assert(Gow165::Played181(dir,id,profile)==blob);
    assert(Gow165::Played181(dir,id,profile).empty());
    blob.back()=9;assert(D::Save(dir/"0.bin",blob,id));
    assert(Gow165::Played181(dir,id,profile)==blob);
    assert(Room(112u<<20,true) && Room(240u<<20,false));
    assert(!Room(192u<<20,true) && Room(192u<<20,false) && !Room(480u<<20,false));
    static_assert(D::MaxBytes == (512u<<20));
    blob.resize(129u<<20);
    const auto large=dir/"large.bin";
    assert(D::Save(large,blob,id,true));
    assert(D::Matches181(large,blob,id));
    blob[0]=0;
    assert(!D::Save(large,blob,id,true));
    blob[0]=32;
    assert(D::Matches181(large,blob,id));
    fs::resize_file(large,blob.size());
    assert(!D::Matches181(large,blob,id));
}
