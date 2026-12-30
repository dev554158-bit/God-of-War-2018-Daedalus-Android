// SPDX-License-Identifier: GPL-2.0-or-later
// C++20 with renderer_vulkan on the include path. Accepts optional
// <hex shader id>-0.spv captures. Never writes a shader to disk.
#include "gow47_spv.h"
#include "gow57_schedule.h"
#include <cassert>
#include <fstream>
#include <string>

using namespace Vulkan::Gow163;
static void check(const std::string& path) {
    const auto filename=path.substr(path.find_last_of("/\\")+1);
    const W id=W(std::stoull(filename,nullptr,16));
    if (!candidate(id)) return;
    assert(Gow57::candidate(id));
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    assert(f && f.tellg()>0 && f.tellg()%4==0);
    Code w(size_t(f.tellg())/4);
    f.seekg(0);
    assert(f.read(reinterpret_cast<char*>(w.data()),w.size()*4));
    Vulkan::Gow47::Prepare(w,id,0);
    Gow57::prepare(w,id);
    const auto saved=w;
    assert(!palettes(w,id) && w==saved);

    const W first=id==0x02cd57bb?101:112;
    std::vector<bool> ptr(w.at(3)),vec(w.at(3));
    std::vector<W> components(w.at(3));
    W reads=0, chains=0;
    for (size_t i=5;i<w.size();) {
        const W* p=w.data()+i;
        W n=p[0]>>16, op=p[0]&65535;
        assert(n && n<=w.size()-i);
        if (op==65 && (p[3]==first || p[3]==first+1)) {
            assert(n==6);
            ptr.at(p[2])=true;
            ++chains;
        } else if (op==61 && ptr.at(p[3])) {
            assert(n==4 && p[1]==22);
            vec.at(p[2])=true;
            ++reads;
        } else if (op==81 && vec.at(p[3])) {
            assert(n==5 && p[1]==10 && p[4]<4);
            assert(!(components.at(p[3]) & (1u<<p[4])));
            components.at(p[3])|=1u<<p[4];
        }
        i+=n;
    }
    assert(chains==24 && reads==24);
    for (size_t i=0;i<vec.size();++i)
        if (vec[i]) assert(components[i]==15);
}
int main(int argc,char** argv) {
    for (W id:{0x02cd57bbu,0xf9f6e0eeu}) {
        Code bad(8192,0);
        bad[0]=0x07230203; bad[3]=8192;
        const auto saved=bad;
        assert(!palettes(bad,id) && bad==saved);
    }
    for (W joint:{0u,1u,255u,0x15555555u,0xffffffffu}) {
        for (W row:{0u,4u,8u}) {
            W index=joint*12+row;
            for (W lane=0;lane<4;++lane)
                assert((index>>2)*16+4*lane==4*(index+lane));
        }
    }
    for (int i=1;i<argc;++i) check(argv[i]);
}
