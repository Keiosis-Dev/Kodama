// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio_core/sink/kodama_sdl_output.h"
#include <cassert>
#include <iostream>
using namespace AudioCore::Sink::Kodama;
int main() {
    std::size_t checks = 0;
    auto check = [&](bool condition) { assert(condition); ++checks; };
    for (std::size_t c = 1; c <= 6; ++c) {
        const auto stride = c * 2;
        for (int n = -5; n < 8192; ++n) {
            const auto f = OutputFrames(n, c);
            check(n <= 0 ? f == 0 : f * stride >= static_cast<std::size_t>(n) &&
                  f * stride - static_cast<std::size_t>(n) < stride);
        }
        check(OutputFrames(std::numeric_limits<int>::max(), c) * stride <=
              static_cast<std::size_t>(std::numeric_limits<int>::max()));
    }
    check(OutputFrames(100, 0) == 0);
    check(OutputFrames(100, 7) == 0);
    std::vector<std::int16_t> scratch;
    scratch.reserve(4096);
    const auto* address = scratch.data();
    std::size_t render_calls = 0, submit_calls = 0, submitted_frames = 0;
    auto render = [&](std::span<std::int16_t> pcm, std::size_t frames) {
        ++render_calls;
        check(pcm.size() == frames * 2);
        check(std::all_of(pcm.begin(), pcm.end(), [](auto s) {return s == 0;}));
        pcm.front() = 42;
    };
    auto submit = [&](std::span<std::int16_t> pcm) {
        ++submit_calls;
        check(pcm.front() == 42);
        check(pcm.back() == 0);
        submitted_frames += pcm.size() / 2;
    };
    // A zero additional request can occur while the total request is positive.
    // It must not consume PCM or append to the host queue.
    for (int i = 0; i < 10000; ++i) RefillOutput(0, 2, scratch, render, submit);
    check(render_calls == 0 && submit_calls == 0 && scratch.empty());
    for (int i = 0; i < 1000; ++i) {
        RefillOutput(960, 2, scratch, render, submit);
        RefillOutput(0, 2, scratch, render, submit);
        RefillOutput(1921, 2, scratch, render, submit);
        check(scratch.data() == address);
    }
    check(render_calls == 2000 && submit_calls == 2000);
    check(submitted_frames == 1000 * (240 + 481));
    std::cout << checks << " SDL refill checks passed\n";
}
