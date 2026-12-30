// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow137_queue.h"
#include <cassert>
#include <array>
using namespace std::chrono_literals;
int main() {
    for (unsigned n:{0u,1u,2u,4u}) {
        Gow137::Queue old(n,8), q(n,8,true,true);
        for (bool compute:{true,false}) {
            assert(!old.Ordered169(false,true,compute));
            assert(q.Ordered169(true,false,compute));
            assert(!q.Ordered169(false,false,compute));
            assert(q.Ordered169(false,true,compute)==(n>=4));
        }
        if (n<2) continue;
        std::promise<void> gate,entered;
        auto signal=gate.get_future().share();
        std::atomic<unsigned> count{};
        Gow137::Demand167 first,second;
        auto f=q.Submit([&]{
            entered.set_value();
            signal.wait();
            first.Offer(q,[&]{++count;});
        });
        assert(entered.get_future().wait_for(2s)==std::future_status::ready);
        auto g=q.Submit([&]{second.Offer(q,[&]{++count;});});
        assert(g.wait_for(2s)==std::future_status::ready);
        assert(f.wait_for(0s)!=std::future_status::ready);
        gate.set_value();
        f.get();g.get();
        assert(!first.Ready(false) && !first.Ready(true));
        assert(!second.Ready(true) && !second.Ready(false));
        q.Drain();
        assert(!count);
        (void)first.Ready(true);
        q.Drain();
        assert(count==1 && first.Ready(true));
        q.Report167();
        assert(!second.Ready(false));
        (void)second.Ready(true);
        q.Drain();
        assert(count==2 && second.Ready(true));
        first.Join();second.Join();
        Gow137::Demand167 later;
        later.Offer(q,[&]{++count;});
        q.Report167();
        (void)later.Ready(true);
        q.Drain();
        assert(count==3 && later.Ready(true));
        later.Join();
        Gow137::Demand167 transient;
        transient.Offer(q,[&]{++count;});
        assert(!transient.Ready(true));
        transient.Join();
        assert(count==3);
    }
}
