// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow137_queue.h"
#include <cassert>
#include <chrono>
#include <array>
using namespace std::chrono_literals;
int main() {
    static_assert(Gow137::Lanes167(true,256,8,false)==4);
    static_assert(Gow137::Lanes167(true,128,8,false)==2);
    static_assert(Gow137::Lanes167(true,256,4,false)==2);
    static_assert(Gow137::Lanes167(false,256,8,false)==2);
    static_assert(Gow137::Lanes167(true,256,8,true)==2);
    Gow137::Queue zero(0,1);
    assert(!zero.Variant167([]{}).valid());
    zero.Submit([]{}).get();
    for(unsigned n : {2u,4u}) {
        Gow137::Queue q(n,2);
        std::promise<void> go,entered,urgent,release;
        auto held=go.get_future().share();
        auto aux=q.Variant167([&]{entered.set_value();held.wait();});
        assert(entered.get_future().wait_for(3s)==std::future_status::ready);
        std::shared_future<void> second;
        std::promise<void> running;
        if(n==4) {
            second=q.Variant167([&]{running.set_value();held.wait();});
            assert(running.get_future().wait_for(3s)==std::future_status::ready);
        }
        auto spare=q.Variant167([]{});
        auto spare2=q.Variant167([]{});
        assert(!q.Variant167([]{}).valid());
        auto needed=q.Submit([&]{urgent.set_value();});
        assert(urgent.get_future().wait_for(3s)==std::future_status::ready);
        assert(spare.wait_for(0s)!=std::future_status::ready);
        Gow137::Demand167 lazy;
        std::atomic<unsigned> made{};
        std::promise<void> finish_variant;
        auto permit=finish_variant.get_future().share();
        lazy.Offer(q,[&]{permit.wait();++made;});
        assert(!lazy.Ready(false));
        assert(!lazy.Ready(true)); // full queue, the factory must survive
        assert(made==0);
        go.set_value();
        q.Drain();
        assert(!lazy.Ready(false) && made==0);
        assert(!lazy.Ready(true));
        finish_variant.set_value();
        q.Drain();
        assert(lazy.Ready(true) && lazy.Ready(true) && made==1);
        lazy.Join();
        if(second.valid())second.get();
        needed.get(); aux.get(); spare.get(); spare2.get();
        std::atomic<unsigned> peak{},count{};
        auto free=release.get_future().share();
        std::promise<void> all;
        auto started=all.get_future();
        for(unsigned i=0;i<n;i++) {
            std::promise<void> now;
            auto ack=now.get_future();
            q.Submit([&,acknowledge=std::move(now)]()mutable{
                if (++peak==n) all.set_value();
                acknowledge.set_value();
                free.wait();
            });
            assert(ack.wait_for(3s)==std::future_status::ready);
        }
        assert(started.wait_for(3s)==std::future_status::ready);
        release.set_value();
        q.Drain();
        // First use has an exact primary even if the optional job is blocked.
        std::promise<void> allow;
        auto gate=allow.get_future().share();
        std::shared_future<void> extra;
        std::promise<unsigned> first;
        auto handle=first.get_future();
        auto base=q.Submit([&]{
            extra=q.Variant167([&]{gate.wait();++count;});
            first.set_value(13);
        });
        assert(handle.wait_for(3s)==std::future_status::ready && handle.get()==13);
        assert(extra.valid() && extra.wait_for(0s)!=std::future_status::ready);
        allow.set_value();
        base.get(); extra.get(); q.Drain(); assert(count==1);
        // Publish out of order, then consume the exact handles in guest order.
        std::vector<std::shared_future<unsigned>> commands;
        for(unsigned i=0;i<2500;i++) {
            std::promise<unsigned> p;
            commands.emplace_back(p.get_future().share());
            q.Submit([p=std::move(p),i]()mutable{
                if(i%7==0) std::this_thread::yield();
                p.set_value(i);
            });
        }
        for(unsigned i=0;i<commands.size();i++)assert(commands[i].get()==i);
        q.Drain();
        q.Report167();
    }
}
