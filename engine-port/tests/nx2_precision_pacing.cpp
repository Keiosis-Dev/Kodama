// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <chrono>
#include <iostream>
#include "video_core/renderer_vulkan/frame_pacer.h"
using namespace std::chrono_literals;
using Clock = Vulkan::FramePacer::Clock;
int main() {
    unsigned checks = 0;
    for (double fps : {30.,60.,90.,120.}) {
        for (u32 presents : {1U,2U,3U,4U}) {
            Vulkan::FramePacer pacer;
            const Clock::time_point start{1s};
            auto now = start;
            for (unsigned i=0; i<90*presents; ++i) {
                const auto target = pacer.Next(now, fps, presents);
                assert(target && *target > now);
                now = *target;
                ++checks;
            }
            const auto expected = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(90./fps));
            const auto error = now - start - expected;
            assert(error > -1us && error < 1us);
            ++checks;
        }
        Vulkan::FramePacer pacer;
        const Clock::time_point start{1s};
        assert(pacer.Next(start,fps,1));
        auto late = start + 2s;
        for (unsigned i=0;i<static_cast<unsigned>(fps/10)+2;++i) {
            auto target = pacer.Next(late,fps,1);
            if (target) { assert(*target >= late); break; }
            ++checks;
        }
        auto switched = pacer.Next(late, fps+1,1);
        assert(switched && *switched > late);
        ++checks;
    }
    std::cout << checks << " upstream schedule checks passed (not timer measurements)\n";
}
