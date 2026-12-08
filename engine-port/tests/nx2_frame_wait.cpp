// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <chrono>
#include <iostream>
#include "video_core/renderer_vulkan/frame_pacer.h"
#include "video_core/renderer_vulkan/kodama_frame_wait.h"
using namespace std::chrono_literals;
using Clock = Vulkan::FramePacer::Clock;
struct FakeClock {
    using time_point = Clock::time_point;
    static inline time_point current{};
    static time_point now() { return current; }
};
int main() {
    unsigned waits = 0, checks = 0;
    auto sleeper = [&](auto deadline) { assert(deadline > FakeClock::current); ++waits; FakeClock::current = deadline; };
    auto wait = [&](auto deadline) { Vulkan::Kodama::WaitForDeadline<FakeClock>(deadline, sleeper); };
    FakeClock::current = Clock::time_point{1s};
    wait(FakeClock::current); assert(waits == 0); ++checks;
    wait(FakeClock::current - 1ms); assert(waits == 0); ++checks;
    for (double fps : {30.,60.,90.,120.}) {
        for (u32 presents : {1U,2U,3U,4U}) {
            Vulkan::FramePacer pacer;
            const auto start = FakeClock::current;
            const auto first_waits = waits;
            for (unsigned i=0; i<90*presents; ++i) {
                const auto target = pacer.Next(FakeClock::current, fps, presents);
                assert(target); wait(*target); assert(FakeClock::current == *target); ++checks;
            }
            const auto expected = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(90./fps));
            auto error = FakeClock::current - start - expected;
            assert(error > -1us && error < 1us);
            assert(waits-first_waits == 90*presents); ++checks;
        }
    }
    const auto deadline = Clock::now()+3ms;
    Vulkan::Kodama::WaitForFrameDeadline(deadline);
    assert(Clock::now() >= deadline); ++checks;
    Vulkan::Kodama::WaitForFrameDeadline(Clock::now()-10ms); ++checks;
    std::cout << checks << " deadline and pacing checks passed\n";
}
