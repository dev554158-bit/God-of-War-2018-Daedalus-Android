// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow166_plan.h"
#include <cassert>
#include <chrono>
#include <vector>

namespace fs=std::filesystem;
struct Profile {
    unsigned ubo{2};
    std::array<char,64> gow_cache_identity{};
    bool operator==(const Profile&) const = default;
};
int main(int argc,char**argv) {
    assert(argc==2);
    const fs::path scratch(argv[1]);
    assert(!fs::exists(scratch));
    const auto root=scratch/"gpu-r106";
    const auto active=root/std::string(64,'a')/"runtime";
    const auto source=root/std::string(64,'b')/"runtime"/"cache"/"CUSA07408";
    fs::create_directories(active);
    fs::create_directories(source);
    Profile current;
    current.gow_cache_identity.fill('a');
    auto find=[&](unsigned n=0){return Gow166::Find(active,current,"CUSA07408",n,13,12,140);};
    assert(!find().keys);
    auto write=[&](std::string name,const auto& data){
        std::ofstream(source/name,std::ios::binary).write(
            reinterpret_cast<const char*>(&data),sizeof(data));
    };
    Profile prior=current;
    prior.gow_cache_identity.fill('b');
    write("profile.bin",prior);
    const std::array<unsigned,6> meta{12,140};
    const std::array<unsigned,6> module{0x07230203};
    const std::array<unsigned,4> key{13,1};
    write("a.key",key);write("a.spv",module);
    assert(!find().keys);
    write("a.meta",meta);
    assert(find().keys==1 && find().directory==source);
    assert(!find(1).keys);
    assert(!Gow166::Find(active,current,"CUSA07410",0,13,12,140).keys);
    assert(!Gow166::Find(active,current,"CUSA07408",0,13,12,141).keys);
    write("profile.bin",current);
    assert(!find().keys);
    ++prior.ubo;write("profile.bin",prior);
    assert(!find().keys);
    --prior.ubo;write("profile.bin",prior);
    fs::create_symlink(source/"a.key",source/"b.key");
    assert(!find().keys);
    fs::remove(source/"b.key");
    fs::resize_file(source/"a.key",5);
    assert(!find().keys);
    write("a.key",key);
    write("live.bin",key);
    fs::create_directories(source/"driver-v1");
    write("driver-v1/0.bin",key);
    for (unsigned i=1;i<2048;++i) write(std::to_string(i)+".key",key);
    const auto start=std::chrono::steady_clock::now();
    const auto chosen=find();
    assert(chosen.keys==2048);
    assert(fs::is_empty(active));
    assert(fs::exists(source/"driver-v1/0.bin"));
    assert(fs::exists(source/"live.bin"));
    std::printf("selection %.3f ms\n",std::chrono::duration<double,std::milli>(
        std::chrono::steady_clock::now()-start).count());
    fs::remove_all(scratch);
}
