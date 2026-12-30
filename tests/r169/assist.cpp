// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow137_queue.h"
#include <cassert>
#include <atomic>
using namespace std::chrono_literals;
static std::atomic<bool> allowed;
static bool permit(){return allowed.load();}
int main() {
    assert(!Gow137::Headroom169(nullptr));
    for (auto total:{5000000u,7500000u}) for(auto free:{500000u,1900000u}) {
        auto* f=std::tmpfile();
        assert(f);
        std::fprintf(f,"MemTotal: %u kB\nMemFree: 1234 kB\nMemAvailable: %u kB\n",total,free);
        std::rewind(f);
        assert(Gow137::Headroom169(f)==(total==7500000 && free==1900000));
        std::fclose(f);
    }
    Gow137::Queue q(2,8,true,true,permit);
    assert(q.Workers()==3);
    for(bool open : {false,true,false}) {
        allowed=open;
        std::promise<void> release,both,third;
        auto gate=release.get_future().share();
        std::atomic<unsigned> active{};
        for (int i=0;i<2;++i)
            q.Submit([&]{if(++active==2)both.set_value();gate.wait();});
        assert(both.get_future().wait_for(2s)==std::future_status::ready);
        auto aux=q.Variant167([]{});
        assert(aux.wait_for(10ms)==std::future_status::timeout);
        auto started=third.get_future();
        q.Submit([&]{third.set_value();gate.wait();});
        assert((started.wait_for(open?2s:20ms)==std::future_status::ready)==open);
        release.set_value();
        q.Drain();
        aux.get();
        started.get();
        q.Report167();
        std::this_thread::sleep_for(260ms);
    }
}
