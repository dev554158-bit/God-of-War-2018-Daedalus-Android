#include "driver_cache_file.h"
#include <cassert>
#include <csignal>
#include <sys/resource.h>
namespace D = Vulkan::DriverCacheFile;
namespace fs = std::filesystem;
int main(int argc, char** argv) {
    assert(argc == 3);
    const fs::path path = argv[2];
    const std::string mode = argv[1];
    const D::Identity id{1,2,3,{}};
    constexpr size_t large = 513u << 20;
    if (mode == "load") {
        auto data = D::Load(path,id);
        assert(data.size() == large && data.back() == 77);
        return 0;
    }
    if (mode == "save") {
        int reads = 0;
        auto data = D::Capture([&](size_t* size, void* dst) {
            if (!dst) { *size = reads >= 5 ? large : 64u << reads; return 0; }
            if (reads++ < 5) return 5; // VK_INCOMPLETE
            auto* p = static_cast<unsigned char*>(dst);
            p[0]=32; p[4]=1; p[8]=1; p[12]=2; p[*size-1]=77;
            return 0;
        });
        assert(reads == 6 && D::Save(path,data,id,true));
        return 0;
    }
    if (mode == "memory") {
        rlimit limit{32u<<20,32u<<20};
        assert(!setrlimit(RLIMIT_AS,&limit));
        assert(D::Capture([](size_t* size,void*) { *size=513u<<20; return 0; }).empty());
        return 0;
    }
    std::vector<std::uint8_t> blob(256);
    blob[0]=32; blob[4]=1; blob[8]=1; blob[12]=2;
    const bool prior = mode == "prior";
    if (prior) assert(D::Save(path,blob,id,true));
    std::signal(SIGXFSZ,SIG_IGN);
    rlimit limit{100,100};
    assert(!setrlimit(RLIMIT_FSIZE,&limit));
    blob.back()=1;
    assert(!D::Save(path,blob,id,true));
    assert(!fs::exists(path.string()+".tmp"));
    blob.back()=0;
    if (prior) assert(D::Load(path,id)==blob);
    else assert(!fs::exists(path));
}
