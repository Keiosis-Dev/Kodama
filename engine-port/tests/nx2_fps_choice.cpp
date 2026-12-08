// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <chrono>
#include <iostream>
#include <limits>
#include "core/hle/service/nx2_present_pacer.h"
using namespace std::chrono_literals;
int main() {
    unsigned checks = 0;
    for (int choice = -2; choice <= 34; ++choice) {
        for (bool unlocked : {false, true}) {
            for (unsigned original : {0u, 30u, 60u, 120u, 480u}) {
                for (unsigned forced : {0u, 24u, 60u, 240u}) {
                    const auto expected = forced ? forced : unlocked && choice >= 1 && choice <= 31
                        ? static_cast<unsigned>(29 + choice) : original;
                    assert(Service::KodamaFpsLimit(choice, unlocked, forced, original) == expected);
                    ++checks;
                }
            }
        }
    }
    for (int fps = 30; fps <= 60; ++fps) {
        const auto cap = Service::KodamaFpsLimit(fps-29, true, 0, 0);
        const auto ns = std::chrono::nanoseconds{1'000'000'000LL / fps};
        assert(Service::PacedInterval(0ns, cap) == ns);
        assert(Service::PacedInterval(40ms, cap) == 40ms);
        assert(Service::PacedInterval(1ns, cap) == ns);
        const auto start = std::chrono::steady_clock::time_point{1s};
        assert(Service::DisplayVsyncDeadline(start, start, cap) == start + ns);
        assert(Service::KodamaFpsLimit(fps-29, false, 0, 0) == 0);
        checks += 5;
    }
    assert(Service::KodamaFpsLimit(std::numeric_limits<int>::max(), true, 0, 0) == 0);
    assert(Service::KodamaFpsLimit(std::numeric_limits<int>::min(), true, 0, 0) == 0);
    std::cout << checks+2 << " FPS choice policy/pacing checks passed\n";
}
