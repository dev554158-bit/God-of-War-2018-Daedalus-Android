#include "gow180_plan.h"
#include <cassert>
using namespace Gow180;
struct Buffer {
    unsigned active{};
    unsigned unused[3]{};
    bool operator==(const Buffer& b) const { return active==b.active; }
};
struct Sampler {
    unsigned char flags{};
    bool operator==(const Sampler& b) const { return (flags&3)==(b.flags&3); }
};
struct Spec { std::vector<Buffer> buffers; std::vector<Sampler> samplers; };

int main() {
    Spec spec{{Buffer{1}},{Sampler{2}}};
    Bytes prior(500+16+24+1);
    prior[476]=1;
    prior.back()=2;
    Bytes data(prior.begin()+24,prior.end());
    prior[481]=255;
    prior.back()|=128;
    assert(Matches214(spec,data,prior));
    for (auto index:{316,468,476,500,540}) {
        prior[index]^=1;
        assert(!Matches214(spec,data,prior));
        prior[index]^=1;
    }
    prior.pop_back();
    assert(!Matches214(spec,data,prior));
    assert(!Matches214(spec,{},{}));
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
