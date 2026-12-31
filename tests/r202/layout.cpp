// Validate remapping against a stream of independent ABI-12 fixtures.
// Input is only used by this host verifier, never by the offline generator.
#include "shader_recompiler/gow202_layout.h"
#include <array>
#include <cassert>
#include <iostream>
using U=std::uint32_t;
using B=std::uint8_t;
template<int N> struct Fetch {
    std::array<std::uint16_t,N> offsets{};
    B load_mask{};
    explicit Fetch(const B* base) {
        std::memcpy(offsets.data(),base+N*4,N*2);
        load_mask=base[10*N];
    }
};
int main(){
    std::array<B,10336> src{},dst{};
    std::vector<U> projected;
    unsigned all=0,layout=0,equal=0;
    U header[5]{};
    while(std::cin.read(reinterpret_cast<char*>(header),20)) {
        auto [b,i,s,n,m]=header;
        assert(n<=65536 && m<=65536);
        std::vector<U> flat(n),expected(m);
        std::cin.read(reinterpret_cast<char*>(src.data()),src.size());
        std::cin.read(reinterpret_cast<char*>(dst.data()),dst.size());
        std::cin.read(reinterpret_cast<char*>(flat.data()),4*n);
        std::cin.read(reinterpret_cast<char*>(expected.data()),4*m);
        assert(std::cin);
        Gow202::Layout table{src,flat,{}};
        ++all;
        bool ok=table.valid(b,i,s) && table.reset(projected,m);
        for (unsigned j=0;ok && j<i;++j)
            ok=table.copy(projected,Fetch<8>(&dst[2248+112*j]),2248,j);
        for (unsigned j=0;ok && j<b;++j)
            if (!dst[56*j+48]) ok=table.copy(projected,Fetch<4>(&dst[56*j]),0,j);
        for (unsigned j=0;ok && j<s;++j) {
            auto at=9424+52*j;
            ok=table.copy(projected,Fetch<4>(&dst[at]),9424,j);
            if (ok && dst[at+44]==5) {
                std::uint16_t offset;
                std::memcpy(&offset,&dst[at+46],2);
                ok=src[at+44]==5 && table.move(projected,offset,at+46,0xff000);
            }
        }
        layout+=ok;
        equal+=ok && expected==projected;
    }
    U flat[]={1,2};
    src.fill(0);
    Gow202::Layout table{src,flat,{}};
    assert(!table.reset(projected,15) && table.reset(projected,16));
    assert(table.move(projected,2,0));
    src[0]=1;
    assert(!table.move(projected,2,0) && !table.move(projected,16,0));
    src[0]=2;
    assert(!table.move(projected,0,0));
    assert(!table.valid(41,0,0));
    std::cout<<all<<" "<<layout<<" "<<equal<<"\n";
}
