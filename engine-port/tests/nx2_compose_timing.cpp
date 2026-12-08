// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/hle/service/vi/kodama_compose_timing.h"
#include <atomic>
#include <cassert>
#include <iostream>
#include <random>
#include <thread>
#include <vector>
using Service::VI::Kodama::ComposeTimingSnapshot;
using Service::VI::Kodama::ComposeTiming;

int main() {
    ComposeTimingSnapshot snapshot;
    auto initial = snapshot.Read();
    assert(initial.swap_interval == 1 && initial.speed_scale == 1.0f);
    std::mt19937 rng(106);
    for (int i=0; i<50000; ++i) {
        const auto interval = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(rng()));
        const auto bits = static_cast<std::uint32_t>(rng());
        snapshot.Publish({interval, std::bit_cast<float>(bits)});
        auto result = snapshot.Read();
        assert(result.swap_interval == interval);
        assert(std::bit_cast<std::uint32_t>(result.speed_scale) == bits);
    }
    snapshot.Publish({1, 1.0f});
    std::atomic_bool start{false};
    std::atomic<unsigned> ready{0};
    std::vector<std::thread> readers;
    for (int i=0; i<4; ++i) {
        readers.emplace_back([&] {
            ready.fetch_add(1);
            while (!start.load()) std::this_thread::yield();
            for (int n=0; n<250000; ++n) {
                auto state = snapshot.Read();
                assert(state.swap_interval >= 1 && state.swap_interval <= 4096);
                assert(state.speed_scale == static_cast<float>(state.swap_interval));
            }
        });
    }
    while (ready.load()!=4) std::this_thread::yield();
    start.store(true);
    for (int n=0; n<500000; ++n) {
        const auto interval = 1+n%4096;
        snapshot.Publish({interval, static_cast<float>(interval)});
    }
    for (auto& reader: readers) reader.join();
    auto final = snapshot.Read();
    assert(final.swap_interval == 1+499999%4096);
    assert(final.speed_scale == static_cast<float>(final.swap_interval));
    std::cout << "50000 exact snapshot round trips and 1000000 concurrent reads passed\n";
}
