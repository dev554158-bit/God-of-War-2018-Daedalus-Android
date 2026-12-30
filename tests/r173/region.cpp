// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow137_queue.h"
#include <cassert>
#include <array>
#include <vector>
int main() {
    Gow173::Region queue;
    std::vector<int> out;
    std::array<int,4096> owners{};
    auto put=[&](int a,int b,int id){
        queue.Add(a,b,&owners[id],std::packaged_task<void()>([&,id]{out.push_back(id);}));
    };
    put(1,2,0);put(3,2,1);put(4,0,2);put(2,2,3);
    queue.See(3);queue.See(3);queue.See(9);queue.See(4);
    assert(queue.Size()==4);
    queue.Take()();assert(out.back()==2);
    queue.See(2);queue.See(2);
    queue.Promote(&owners[3])();assert(out.back()==3);
    assert(!queue.Promote(&owners[3]).valid());
    queue.Take()();assert(out.back()==1);
    queue.Take()();assert(out.back()==0);
    queue.See(1);
    assert(!queue.Take().valid() && !queue.Size());
    for(unsigned n=0;n<4096;++n)put(n,n+1,n);
    for(unsigned n=0;n<4096;++n){queue.See(n);if(n%2)queue.Take()();}
    while(queue.Size())queue.Take()();
    assert(out.size()==4100);
    Gow137::Queue q(4);
    std::promise<void> release;
    auto gate=release.get_future().share();
    std::atomic<unsigned> active{};
    std::vector<std::shared_future<void>> tickets;
    for(unsigned i=0;i<4096;++i) {
        tickets.push_back(q.Submit([&,i]{
            if(i<3){++active;gate.wait();}
            ++owners[i];
        },&owners[i],i+1,0));
    }
    while(active!=3)std::this_thread::yield();
    assert(q.Promote170(&owners.back()));
    tickets.back().get();
    assert(owners.back()==1 && !owners[3]);
    release.set_value();
    q.Drain();
    for(auto& t:tickets)t.get();
    for(auto n:owners)assert(n==1);
}
