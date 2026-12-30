// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow170_recent.h"
#include <cassert>
int main(int argc,char**argv) {
    assert(argc==2);
    namespace fs=std::filesystem;
    const fs::path dir=argv[1];
    assert(fs::create_directory(dir));
    Gow170::Recent a,b,c,d;
    a.Open(dir,"CUSA07408");
    assert(!a.Later(1));
    a.Used(9);
    a.Save();
    b.Open(dir,"CUSA07408");
    assert(!b.Later(9) && b.Later(1));
    c.Open(dir,"CUSA07410");
    assert(!c.Later(1));
    std::ofstream(dir/"CUSA07408.recent170",std::ios::app|std::ios::binary).put('x');
    d.Open(dir,"CUSA07408");
    assert(!d.Later(1));
    fs::remove(dir/"CUSA07408.recent170");
    fs::remove(dir);
}
