"""Frame pacing and runtime switches, without a game or Android device."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ZeroFG(unittest.TestCase):
    def test_budget(self):
        src = r"""
#include "gow211_pacing.h"
#include <cassert>
using namespace std::chrono_literals;
using B=Vulkan::FrameBudget211;
int main() {
    assert(B::fit(0ns,4,120).count==1);
    assert(B::fit(200ms,4,120).count==1);
    assert(B::fit(33333333ns,4,60).count==2);
    assert(B::fit(33333333ns,4,90).count==3);
    assert(B::fit(33333333ns,4,120).count==4);
    assert(B::fit(16666667ns,4,120).count==2);
    assert(B::fit(16666667ns,4,60).count==1);
    for(unsigned hz:{60,90,120,144})
        for(unsigned mult:{1,2,3,4})
            for(int i=1;i<=200;++i) {
                auto result=B::fit(i*1ms,mult,hz);
                assert(result.count>=1 && result.count<=mult);
                assert(result.interval.count()*std::min(hz,120u)>=1000000000);
            }
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/"budget"
            subprocess.run(["g++","-std=c++20","-I",ROOT/"gpu/shadps4/video_core/renderer_vulkan",
                            "-x","c++","-","-o",exe],check=True,text=True,input=src)
            subprocess.run([exe],check=True)
