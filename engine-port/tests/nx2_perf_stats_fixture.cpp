// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <mutex>
#include <optional>
#include <span>
#include <thread>
#include <vector>
#include "common/common_types.h"
// Test-only access for deterministic interval and counter assertions.
#define private public
#include "core/perf_stats.h"
#undef private
using namespace std::chrono_literals;
using DoubleSecs = std::chrono::duration<double>;
using std::chrono::duration_cast;
using std::chrono::microseconds;
namespace Core {
PerfStats::PerfStats(u64 title_id_) : title_id(title_id_) {}
PerfStats::~PerfStats() = default;
#include "stats_methods.inc"
}
int main() {
    Core::PerfStats p(0);
    // No presented system frames: no NaN or infinity.
    p.reset_point = Core::PerfStats::Clock::now() - 1s;
    auto r = p.GetAndResetStats(500ms);
    assert(r.frametime == 0 && r.system_fps == 0 && r.average_game_fps == 0);
    assert(r.emulation_speed > 0.45 && r.emulation_speed <= 0.5);
    // First nonzero FPS interval is not incorrectly halved.
    p.reset_point = Core::PerfStats::Clock::now() - 1s;
    for (int i=0; i<60; ++i) p.EndGameFrame();
    p.system_frames = 30; p.accumulated_frametime = 300ms;
    p.max_system_frame_gap = 75ms;
    r = p.GetAndResetStats(1500ms);
    assert(r.average_game_fps > 59 && r.average_game_fps <= 60);
    assert(r.system_fps > 29 && r.system_fps <= 30);
    assert(std::abs(r.frametime - .01) < 1e-9);
    assert(std::abs(r.max_system_frame_gap - .075) < 1e-9);
    assert(p.max_system_frame_gap == Core::PerfStats::Clock::duration::zero());
    // Clock reversal yields a zero speed rather than a negative number.
    p.reset_point = Core::PerfStats::Clock::now() - 1s;
    r = p.GetAndResetStats(100ms);
    assert(r.emulation_speed == 0);
    // Invalid host interval preserves pending frames.
    p.reset_point = Core::PerfStats::Clock::now() + 1h;
    p.EndGameFrame(); r = p.GetAndResetStats(100ms);
    assert(r.average_game_fps == 0 && p.game_frames.load() == 1);
    p.reset_point = Core::PerfStats::Clock::now() - 1ms;
    // Multiple producers and one real stats sampler. Recover exact per-interval count
    // from the stored raw (not smoothed) FPS and the exact measured duration.
    std::atomic<int> finished{0};
    std::vector<std::thread> producers;
    constexpr int jobs=100000;
    for (int i=0; i<4; ++i) producers.emplace_back([&]{
        for (int j=0; j<jobs; ++j) p.EndGameFrame();
        ++finished;
    });
    long long total=0;
    auto sample=[&]{
        const auto before=p.reset_point;
        auto sample_result=p.GetAndResetStats(100ms);
        assert(std::isfinite(sample_result.frametime));
        if(p.reset_point!=before) total+=std::llround(p.previous_fps * DoubleSecs(p.reset_point-before).count());
    };
    while(finished.load()!=4) { sample(); std::this_thread::yield(); }
    for(auto& thread:producers) thread.join();
    sample();
    assert(total==4LL*jobs+1);
    std::cout << "Perf stats: empty, initial FPS, reversed time, invalid interval and " << total << " frame increments conserved\n";
}
