#include "gow180_plan.h"
#include <cassert>
using namespace Gow180;
int main() {
    Bytes a(1612),b(1612),c(1612);
    b[32]=7;
    c[192]=1;
    Fragment202 p{},q{};
    p.id=42; q.id=43;
    using Pair=Sources::Pair;
    std::vector<Pair> rows{{nullptr,&a,false,&p},{&a,&a},{nullptr,&c,false,&p},
                           {nullptr,&b,false,&p},{nullptr,&a,false,&q},{&b,&b}};
    Group203(rows);
    assert(rows[0].a==&a && rows[1].a==&b && rows[2].c==&a &&
           rows[3].c==&b && rows[4].c==&c && rows[5].fragment==&q);
    Replay203 memo;
    unsigned calls=0,reuse=0;
    auto emit=[&]{ ++calls; a[1600]=9; a[1601]=3; return true; };
    assert(memo.prepare(42,a,reuse,emit));
    assert(memo.prepare(42,b,reuse,emit));
    assert(b[1600]==9 && b[1601]==3 && b[32]==7 && calls==1);
    auto fail=[&]{ ++calls; return false; };
    assert(!memo.prepare(42,c,reuse,fail));
    assert(!memo.prepare(42,c,reuse,emit));
    assert(!c[1600] && calls==2 && reuse==2);
    assert(memo.prepare(43,c,reuse,emit) && calls==3);
}
