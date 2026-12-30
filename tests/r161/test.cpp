// SPDX-License-Identifier: GPL-2.0-or-later
// Optional positional inputs are the original 36a43e99 and ded513de SPIR-V
// captures, in that order. Build with C++20 and the renderer include path.
#include "gow57_schedule.h"
#include <bit>
#include <cassert>
#include <fstream>
#include <random>

using namespace Vulkan::Gow161;

static void equivalence() {
    std::mt19937 rng(161);
    std::uniform_real_distribution<float> sample(-3.f,3.f);
    for (unsigned mask=0;mask<4096;++mask) {
        std::array<float,56> a{};
        for (auto& x:a) x=sample(rng);
        a[48]=0;
        auto b=a;
        const int count=std::popcount(mask);
        for (int i=0;i<count;++i) {
            float value=a[0];
            for (int j=1;j<56;++j) value=i==j ? a[j] : value;
            const float y=std::clamp(value-a[15],0.f,1.f);
            for (int j=0;j<56;++j) if (j==16 || i==j) a[j]=y;
            a[48]+=a[16];
        }
        const float pivot=b[15];
        for (int i=0;i<12;++i) {
            const float y=std::clamp(b[i]-pivot,0.f,1.f);
            b[48]=i<count ? b[48]+y : b[48];
            b[i]=i<count ? y : b[i];
            b[16]=i<count ? y : b[16];
        }
        assert(!std::memcmp(a.data(),b.data(),sizeof(a)));
    }
}

static void check(const char* path, W hash, size_t expected) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    assert(f && f.tellg()>0 && f.tellg()%4==0);
    Code code(size_t(f.tellg())/4);
    f.seekg(0);
    assert(f.read(reinterpret_cast<char*>(code.data()),code.size()*4));
    Code bad=code;
    bad.back()^=1;
    const Code save=bad;
    assert(!lighting(bad,hash) && bad==save);
    assert(!lighting(code,0));
    Gow57::prepare(code,hash);
    // The two post-R161 layouts lose 87 equality/select pairs in R162.
    if (!std::getenv("GOW162_NO_MASK")) expected-=87*7;
    assert(code.size()==expected);
    const Code transformed=code;
    assert(!lighting(code,hash) && code==transformed);
    unsigned sub=0,add=0,exits=0,strict=0;
    bool body=false;
    std::vector<bool> precise(code[3]);
    for (size_t i=5;i<code.size();) {
        const auto p=code.data()+i;
        W n=p[0]>>16,op=p[0]&65535;
        assert(n && n<=code.size()-i);
        if (op==71 && n==3 && p[2]==42) precise.at(p[1])=true;
        if (op==248) body=p[1]==105;
        if (body) {
            assert(op!=246 && op!=245 && op!=250 && op!=62);
            if (op==131 || op==129) {
                strict+=precise.at(p[2]);
                sub+=op==131; add+=op==129;
            }
            exits+=op==249 && p[1]==109;
        }
        i+=n;
    }
    assert(sub==12 && add==12 && strict==24 && exits==1);
}
int main(int argc,char** argv) {
    equivalence();
    for (auto hash:{0x36a43e99u,0xded513deu}) {
        Code invalid(hash==0x36a43e99u?21259:21226,0);
        const auto saved=invalid;
        assert(!lighting(invalid,hash) && invalid==saved);
    }
    assert(argc==1 || argc==3);
    if (argc==3) {
        check(argv[1],0x36a43e99,20503);
        check(argv[2],0xded513de,20470);
    }
}
