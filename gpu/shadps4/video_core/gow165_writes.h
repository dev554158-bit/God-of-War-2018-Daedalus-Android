// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <condition_variable>
#include <future>
#include <mutex>
#include <queue>
#include <utility>

namespace Storage {
// A single lock orders the admission cutoff with enqueue and dequeue.
// There is no separate request count that can drift away from the FIFO.
class RecipeWrites {
    std::mutex mutex;
    std::condition_variable ready;
    std::queue<std::packaged_task<void()>> pending;
    bool accepting{};
public:
    void Open() {
        std::lock_guard lock(mutex);
        accepting = true;
    }
    bool Push(std::packaged_task<void()> task) {
        {
            std::lock_guard lock(mutex);
            if (!accepting) return false;
            pending.emplace(std::move(task));
        }
        ready.notify_one();
        return true;
    }
    void Close() {
        {
            std::lock_guard lock(mutex);
            accepting = false;
        }
        ready.notify_all();
    }
    void Run() {
        for (;;) {
            std::packaged_task<void()> task;
            {
                std::unique_lock lock(mutex);
                ready.wait(lock, [&] { return !accepting || !pending.empty(); });
                if (pending.empty()) return;
                task = std::move(pending.front());
                pending.pop();
            }
            task();
        }
    }
};
}
