// SPDX-License-Identifier: GPL-2.0-or-later
// C++20, include the renderer_vulkan directory. Optionally pass original
// capture paths named <hex shader id>-0.spv. No game data is required.
#include "gow47_spv.h"
#include "gow57_schedule.h"
#include <array>
#include <bit>
#include <cassert>
#include <fstream>
#include <random>
#include <string>

using namespace Vulkan::Gow162;

static void masks() {
    std::mt19937 rng(162);
    for (W bits=0;bits<4096;++bits) {
        W index=0;
        for (W pending=bits;pending;pending&=pending-1) {
            assert(index<12);
            assert((pending & ~(1u<<std::countr_zero(pending)))==(pending & (pending-1)));
            for (W slot=0;slot<64;++slot) {
                const W value=rng(), alternate=rng();
                const W original=index==slot?value:alternate;
                const W pruned=slot<12 && index==slot?value:alternate;
                assert(original==pruned);
            }
            ++index;
        }
        assert(index==W(std::popcount(bits)));
    }
}

static void lanes() {
    std::mt19937 rng(161);
    for (const auto& row:lookups) {
        for (W group=0;group<256;++group) {
            W index[32], initial[32], result[32];
            bool active[32]{};
            W values[32][96];
            for (W lane=0;lane<32;++lane) {
                index[lane]=group<128?group:group==128?~0u:rng()%128;
                active[lane]=rng()%4!=0;
                initial[lane]=result[lane]=rng();
                for (W j=0;j<row.slots;++j) values[lane][j]=rng();
                W a[96]{};
                std::copy_n(values[lane],row.slots,a);
                for (W size=row.slots,bit=1;size>1;size=(size+1)/2,bit*=2) {
                    for (W k=0;k<size/2;++k) a[k]=a[2*k+!!(index[lane]&bit)];
                    if (size&1) a[size/2]=a[size-1];
                }
                if (active[lane]) result[lane]=index[lane]<row.slots?a[0]:values[lane][0];
                else assert(result[lane]==initial[lane]);
            }
            for (;;) {
                W first=0;
                while (first<32 && !active[first]) ++first;
                if (first==32) break;
                const W broadcast=index[first];
                for (W lane=0;lane<32;++lane) {
                    if (!active[lane] || index[lane]!=broadcast) continue;
                    W expected=values[lane][0];
                    for (W k=1;k<row.slots;++k)
                        if (k==broadcast) expected=values[lane][k];
                    assert(result[lane]==expected);
                    active[lane]=false;
                }
            }
        }
    }
}

static void capture(std::string path) {
    const auto name=path.substr(path.find_last_of("/\\")+1);
    const W id=W(std::stoull(name,nullptr,16));
    if (!lookup(id) && !profile(id)) return;
    assert(Gow57::candidate(id));
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    assert(f && f.tellg()>0 && f.tellg()%4==0);
    Code code(size_t(f.tellg())/4);
    f.seekg(0);
    assert(f.read(reinterpret_cast<char*>(code.data()),code.size()*4));
    Vulkan::Gow47::Prepare(code,id,0);
    Gow57::prepare(code,id);
    auto info=profile(id);
    if (info) assert(code.size()==info->words-7*(info->middle?207:87));
    else assert(code.size()==lookup(id)->words-(lookup(id)->slots==80?796:956));
    const auto saved=code;
    assert(!prune(code,id) && !lower(code,id) && code==saved);
    std::vector<bool> labels(code.at(3));
    std::vector<W> edges;
    for (size_t i=5;i<code.size();) {
        const W* p=code.data()+i;
        const W n=p[0]>>16, op=p[0]&65535;
        assert(n && n<=code.size()-i);
        if (op==248) {
            assert(!labels.at(p[1]));
            labels.at(p[1])=true;
        }
        if (op==249 || op==247 || op==246) edges.push_back(p[1]);
        if (op==246 || op==250) edges.push_back(p[2]);
        if (op==250) edges.push_back(p[3]);
        if (op==245) for (W j=4;j<n;j+=2) edges.push_back(p[j]);
        i+=n;
    }
    for (W target:edges) assert(labels.at(target));
}

int main(int argc, char** argv) {
    masks();
    lanes();
    auto malformed=[](auto& row) {
        Code bad(row.words,0);
        bad[0]=0x07230203; bad[3]=8192;
        const auto saved=bad;
        assert(!prune(bad,row.id) && !lower(bad,row.id) && bad==saved);
    };
    for (auto& row:profiles) malformed(row);
    for (auto& row:lookups) malformed(row);
    for (int i=1;i<argc;++i) capture(argv[i]);
}
