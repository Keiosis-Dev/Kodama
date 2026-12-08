// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio_core/sink/kodama_audio_clock.h"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
using AudioCore::Sink::Kodama::ExpectedPlayedSamples;
int main() {
    using U = std::uint64_t; using I = std::int64_t;
    constexpr U top = std::numeric_limits<U>::max();
    constexpr I lo = std::numeric_limits<I>::min(), hi = std::numeric_limits<I>::max();
    constexpr auto rate = 48000u; constexpr U allowance = 1200;
    std::size_t checks = 0;
    auto check = [&](U actual, U expected) { assert(actual == expected); ++checks; };
    check(ExpectedPlayedSamples(0, 240, 0, 1, rate, allowance), 1200);
    check(ExpectedPlayedSamples(500, 740, 0, 0, rate, allowance), 1700);
    check(ExpectedPlayedSamples(500, 740, 2500000, 0, rate, allowance), 1820);
    check(ExpectedPlayedSamples(500, 740, 5000000, 0, rate, allowance), 1940);
    check(ExpectedPlayedSamples(500, 740, 50000000, 0, rate, allowance), 1940);
    check(ExpectedPlayedSamples(500, 740, lo, hi, rate, allowance), 1700);
    check(ExpectedPlayedSamples(500, 740, hi, lo, rate, allowance), 1940);
    check(ExpectedPlayedSamples(top-10, top, 5000000, 0, rate, allowance), top);
    check(ExpectedPlayedSamples(800, 500, 10000000, 0, rate, allowance), 1700);
    check(ExpectedPlayedSamples(500, 740, 5000000, 0, 0, allowance), 1700);
    // Wide integer reference handles full signed-clock and unsigned-counter ranges.
    std::mt19937_64 rng(105);
    for (int i=0; i<100000; ++i) {
        U min=rng(), max=rng(), pad=rng()%10000;
        I now=static_cast<I>(rng()), last=static_cast<I>(rng());
        std::uint32_t sr=static_cast<std::uint32_t>(rng());
        if (i%2==0) { min=rng()%100000; max=min+rng()%100000; last=static_cast<I>(rng()%1000000000); now=last+static_cast<I>(rng()%20000000)-10000000; sr=rate; }
        const auto base=std::min(min,max);
        const __int128 delta=std::max<__int128>(0,static_cast<__int128>(now)-last);
        const unsigned __int128 estimate=static_cast<unsigned __int128>(base)+static_cast<unsigned __int128>(delta)*sr/1000000000;
        const auto bounded=std::min<unsigned __int128>(estimate,max);
        const auto result=std::min<unsigned __int128>(bounded+pad,top);
        check(ExpectedPlayedSamples(min,max,now,last,sr,pad),static_cast<U>(result));
    }
    for (I t=0; t<=10000000; t+=1000) {
        const U previous = 500;
        check(ExpectedPlayedSamples(previous,previous+240,t,0,rate,allowance),previous+std::min<U>(240,t*rate/1000000000)+allowance);
    }
    std::cout << checks << " audio clock checks passed\n";
}
