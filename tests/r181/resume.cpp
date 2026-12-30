#include "gow196_resume.h"
#include <cassert>
int main(int argc,char** argv) {
    assert(argc==3);
    const std::filesystem::path dir=argv[1];
    const bool second=std::string(argv[2])=="resume";
    Gow196::Progress progress;
    progress.Restore(dir,second ? 123 : 0,987);
    unsigned attempts=0;
    for (unsigned i=1;i<=10000;++i) {
        if (progress.Reuse(i)) continue;
        ++attempts;
        if (second) assert(i==417);
        if (i!=417 || second) progress.done.insert(i);
    }
    assert(attempts==(second ? 1u : 10000u));
    assert(progress.done.size()==(second ? 10000u : 9999u));
    progress.Save(dir,123);
    if (second) {
        progress.Restore(dir,123,987);
        assert(progress.prior.size()==10000);
        progress.Restore(dir,124,987);
        assert(progress.prior.empty());
        progress.Restore(dir,123,986);
        assert(progress.prior.empty());
        std::ofstream(dir/"completed196",std::ios::app)<<"invalid";
        progress.Restore(dir,123,987);
        assert(progress.prior.empty());
    }
}
