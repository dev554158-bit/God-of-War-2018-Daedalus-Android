from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
VK=ROOT/'gpu/shadps4/video_core/renderer_vulkan'


class ColdBatch(unittest.TestCase):
    def test_bounded_results(self):
        code=r"""
#include "gow223_batch.h"
#include <atomic>
#include <cassert>
#include <future>
#include <stdexcept>
#include <vector>
#include <barrier>
struct Pool {
    std::vector<std::future<bool>> jobs;
    template<class F> void Push(F f) {
        jobs.push_back(std::async(std::launch::async,std::move(f)));
    }
    template<class F> void Wait(F tick) {
        for(auto& job:jobs) {
            try { job.get(); } catch(const std::runtime_error&) {}
            tick();
        }
        jobs.clear();
    }
};
int main() {
    Gow223::Batch b;
    Pool pool;
    unsigned completed{}, failed{};
    auto commit=[&](uint64_t tag,bool success) {
        assert(pool.jobs.empty());
        assert(tag==completed++);
        assert(success==(tag%5!=0 && tag%7!=0));
        failed+=!success;
    };
    std::barrier gate(2);
    for (unsigned i=0;i<253;i++) {
        b.tag=i;
        b.Submit(pool,[&,i] {
            if(i<2) gate.arrive_and_wait();
            if(i%7==0) throw std::runtime_error("device exception");
            return i%5!=0;
        });
        assert(b.count<=16);
        if(b.count==16) b.Flush(pool,commit);
    }
    // Cancellation while a partial batch is still in flight.
    b.Flush(pool,commit);
    b.Flush(pool,commit);
    assert(completed==253 && b.queued==253 && b.failed==failed && !b.count);
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe=Path(tmp)/'batch'
            subprocess.run(['g++','-std=c++20','-pthread','-Wall','-Werror','-I',VK,
                            '-x','c++','-','-o',exe],input=code,text=True,check=True)
            subprocess.run([exe],check=True,timeout=15)
