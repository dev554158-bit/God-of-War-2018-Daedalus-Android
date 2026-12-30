// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow165_cache.h"
#include "gow137_queue.h"
#include "../gow165_writes.h"
#include <cassert>
#include <thread>
#include <string>
#include <vector>
#include <array>
#include <stdexcept>

enum class Op : unsigned { Add, Min, Max, Sub };
struct Control {
    bool enable, separate_alpha_blend;
    Op color_func : 3;
    Op alpha_func : 3;
};
static_assert(Gow165::CanDefer(Control{true,false,Op::Add,Op::Max}));
static_assert(!Gow165::CanDefer(Control{true,true,Op::Add,Op::Max}));
static_assert(!Gow165::CanDefer(Control{true,false,Op::Min,Op::Add}));
static_assert(Gow165::CanDefer(Control{false,true,Op::Min,Op::Max}));

int main(int argc,char** argv) {
    assert(argc == 2);
    namespace fs=std::filesystem;
    namespace D=Vulkan::DriverCacheFile;
    const fs::path folder(argv[1]);
    assert(!fs::exists(folder));
    const auto root=folder/"driver-v1"/"test";
    assert(!fs::exists(root));
    D::Identity id{0x5143,0x735,86,{}};
    std::vector<std::uint8_t> data(512);
    const std::uint32_t words[]{32,1,id.vendor,id.device};
    std::memcpy(data.data(),words,sizeof(words));
    const auto primary=root/"0.bin";
    assert(D::Save(primary,data,id));
    assert(Gow165::Take(root,id).empty()); // gameplay is never a donor
    assert(Gow165::Publish(root));
    assert(Gow165::Publish(root));
    auto live=data;
    live.back()=1;
    assert(D::Save(primary,live,id));
    assert(Gow165::TakeProfile(root,id,42u).empty());
    const unsigned profile=42;
    std::ofstream(folder/"profile.bin",std::ios::binary).write(
        reinterpret_cast<const char*>(&profile),sizeof(profile));
    assert(Gow165::TakeProfile(root,id,43u).empty());
    assert(Gow165::TakeProfile(root,id,42u)==data);
    assert(Gow165::Take(root,id).empty()); // interrupted restore
    assert(D::Load(primary,id)==live);
    assert(Gow165::Publish(root));
    auto other=id;
    ++other.driver;
    assert(Gow165::Take(root,other).empty());
    assert(Gow165::Publish(root));
    assert(D::Save(primary,data,id));
    fs::resize_file(root/"offline165.bin",96);
    assert(Gow165::Take(root,id).empty());
    assert(D::Load(primary,id)==data);
    assert(!Gow165::Publish(root/"absent"));
    fs::remove_all(folder);

    Storage::RecipeWrites fifo;
    for (unsigned pass=0; pass<3; ++pass) {
        std::array<unsigned,4> next{};
        fifo.Open();
        std::thread reader([&]{fifo.Run();});
        std::vector<std::thread> producers;
        for(unsigned p=0;p<4;++p) producers.emplace_back([&,p]{
            for(unsigned i=0;i<2048;++i)
                assert(fifo.Push(std::packaged_task<void()>([&,p,i]{
                    assert(next[p]==i);
                    ++next[p];
                })));
        });
        for(auto& t:producers) t.join();
        fifo.Close();
        assert(!fifo.Push(std::packaged_task<void()>([]{})));
        reader.join();
        for(auto n:next) assert(n==2048);
    }

    for(auto n:{0u,2u}) {
        Gow137::Queue q(n,8);
        assert(q.Workers()==n);
        std::vector<std::shared_future<void>> jobs;
        std::vector<std::shared_future<unsigned>> tickets;
        std::promise<void> barrier;
        auto go=barrier.get_future().share();
        const auto producer=std::this_thread::get_id();
        unsigned inline_jobs=0;
        for(unsigned i=0;i<128;++i) {
            std::promise<unsigned> done;
            tickets.push_back(done.get_future().share());
            jobs.push_back(q.Submit([&,i,p=std::move(done)]()mutable{
                if(std::this_thread::get_id()!=producer) go.wait();
                else ++inline_jobs;
                p.set_value(i);
            }));
        }
        assert(inline_jobs>0);
        std::atomic<unsigned long long> waits{};
        barrier.set_value();
        for(unsigned i=0;i<128;++i) {
            assert(Gow165::Wait(tickets[i],waits)==i);
            jobs[i].get();
        }
        auto failure=q.Submit([]{throw std::runtime_error("injected");});
        q.Drain();
        try { failure.get(); assert(false); } catch(const std::runtime_error&) {}
    }
}
