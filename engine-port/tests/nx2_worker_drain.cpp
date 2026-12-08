// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <vector>
#include "common/thread_worker.h"

// Link only host thread-placement stubs. The actual upstream worker template is tested.
namespace Common {
void SetCurrentThreadName(const char*) {}
void SetCurrentThreadPriority(ThreadPriority) {}
void SetCurrentThreadToEfficiencyCores() {}
void SetCurrentThreadToBackgroundWork() {}
void SetCurrentThreadToAllCores() {}
}
using namespace std::chrono_literals;

struct CleanupGate {
    std::promise<void>& entered;
    std::shared_future<void> release;
    ~CleanupGate() { entered.set_value(); release.wait(); }
};

int main() {
    {
        Common::ThreadWorker pool{4, "Concurrent"};
        constexpr size_t jobs = 12000;
        std::vector<std::atomic<unsigned>> hits(jobs);
        std::vector<std::jthread> producers;
        for (size_t p = 0; p < 4; ++p) {
            producers.emplace_back([&, p] {
                for (size_t i = p; i < jobs; i += 4) {
                    pool.QueueWork([&, i] { ++hits[i]; });
                }
            });
        }
        producers.clear();
        std::vector<std::future<void>> drains;
        for (int i = 0; i < 8; ++i) {
            drains.emplace_back(std::async(std::launch::async, [&] { pool.WaitForRequests(); }));
        }
        for (auto& f : drains) { assert(f.wait_for(5s) == std::future_status::ready); f.get(); }
        for (const auto& h : hits) assert(h == 1);
        for (int i = 0; i < 100; ++i) {
            pool.QueueWork([] {});
            pool.WaitForRequests();
        }
    }
    {
        Common::ThreadWorker pool{1, "Cleanup"};
        std::promise<void> entered, release;
        auto cleaning = entered.get_future();
        auto resource = std::unique_ptr<CleanupGate>(new CleanupGate{entered, release.get_future().share()});
        pool.QueueWork([r = std::move(resource)] { (void)r; });
        assert(cleaning.wait_for(5s) == std::future_status::ready);
        auto drain = std::async(std::launch::async, [&] { pool.WaitForRequests(); });
        const bool returned_early = drain.wait_for(30ms) == std::future_status::ready;
        const bool admitted_early = pool.TryQueueWork([] {});
        release.set_value();
        assert(drain.wait_for(5s) == std::future_status::ready);
        drain.get();
        assert(!returned_early && !admitted_early);
        assert(pool.TryQueueWork([] {}));
        pool.WaitForRequests();
    }
    {
        Common::ThreadWorker pool{4, "Waiters"};
        std::promise<void> entered, release;
        auto gate = release.get_future().share();
        auto ready = entered.get_future();
        pool.QueueWork([&] { entered.set_value(); gate.wait(); });
        assert(ready.wait_for(5s) == std::future_status::ready);
        std::array<std::future<void>, 4> drains;
        for (auto& f : drains) f = std::async(std::launch::async, [&] { pool.WaitForRequests(); });
        bool premature = false;
        for (auto& f : drains) premature |= f.wait_for(10ms) == std::future_status::ready;
        release.set_value();
        for (auto& f : drains) { assert(f.wait_for(5s) == std::future_status::ready); f.get(); }
        assert(!premature);
    }
    {
        Common::StatefulThreadWorker<int> pool{2, "Stateful", [] { return 7; }};
        std::atomic<int> sum{};
        for (int i = 0; i < 100; ++i) pool.QueueWork([&](int* value) { sum += *value; });
        pool.WaitForRequests();
        assert(sum == 700);
    }
    {
        Common::ThreadWorker pool{2, "Stop"};
        std::stop_source stop;
        std::promise<void> release;
        auto gate = release.get_future().share();
        std::atomic<int> entered{}, completed{};
        std::promise<void> ready;
        auto running = ready.get_future();
        for (int i = 0; i < 2; ++i) pool.QueueWork([&] { if (++entered == 2) ready.set_value(); gate.wait(); ++completed; });
        assert(running.wait_for(5s) == std::future_status::ready);
        // A pre-requested token synchronously requests stop on every worker when the drain starts.
        stop.request_stop();
        auto drain = std::async(std::launch::async, [&] { pool.WaitForRequests(stop.get_token()); });
        const bool premature = drain.wait_for(30ms) == std::future_status::ready;
        release.set_value();
        assert(drain.wait_for(5s) == std::future_status::ready); drain.get();
        pool.WaitForRequests();
        assert(!premature && completed == 2);
    }
    {
        Common::ThreadWorker pool{4, "IdleStop"};
        std::stop_source stop;
        stop.request_stop();
        pool.WaitForRequests(stop.get_token());
    }
    std::cout << "Worker drain: 12000 exactly-once jobs, repeated drains, concurrent waiters, cleanup, admission, state, stop passed\n";
}
