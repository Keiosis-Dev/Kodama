// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstdint>
#include <iostream>
#include "common/kodama_speed_policy.h"
int main() {
    using Settings::Kodama::NonzeroSpeedPercent;
    for (unsigned n=0; n<=65535; ++n) {
        const auto p=NonzeroSpeedPercent(static_cast<std::uint16_t>(n));
        assert(p == (n == 0 ? 100 : n));
        assert(p > 0);
    }
    std::cout << "65536 speed percentages verified\n";
}
