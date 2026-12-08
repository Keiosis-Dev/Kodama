// SPDX-License-Identifier: GPL-3.0-or-later
#include "video_core/renderer_vulkan/kodama_thermal_boost.h"
#include <atomic>
#include <cassert>
#include <iostream>
#include <limits>
#include <sstream>
#include <thread>
using namespace Vulkan::Kodama;
using namespace std::chrono_literals;
int main() {
    unsigned checks=0;
    auto check=[&](bool value){ assert(value); ++checks; };
    auto parse=[](const std::string& text){std::istringstream input{text}; return ParseHostMemory(input);};
    auto sample=parse("MemTotal: 10000000 kB\nSwapFree:\t8000 kB\nMemAvailable: 1500000 kB\nSwapTotal: 16000 kB\n");
    check(sample && sample->available_kib==1500000 && sample->swap_total_kib==16000 && sample->swap_free_kib==8000);
    check(parse("MemAvailable: 0 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB").has_value());
    for(const auto& bad: {"", "MemAvailable: -1 kB", "MemAvailable: 18446744073709551616 kB", "MemAvailable: 1 MB", "MemAvailable: 1kB", "MemAvailable: 1 kB x", "MemAvailable: 1 kB\nMemAvailable: 2 kB"})
        check(!parse(std::string(bad)+"\nSwapTotal: 0 kB\nSwapFree: 0 kB\n"));
    check(!parse("MemAvailable: 1 kB\nSwapTotal: 0 kB\nSwapFree: 1 kB\n"));
    check(!parse("MemAvailable: 1 kB\nSwapTotal: 0 kB\n"));
    check(parse("MemAvailable: 18446744073709551615 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB").has_value());
    const auto t=Clock::time_point{}+100s;
    constexpr auto lo=MemoryBoostGate::LowKiB, hi=MemoryBoostGate::RecoveryKiB;
    const HostMemorySample healthy{hi,0,0}, low{lo-1,0,0}, middle{lo,0,0}, swap_pressure{hi-1,100,49};
    MemoryBoostGate gate;
    check(gate.Observe(healthy,t)); check(gate.Observe(middle,t+1s));
    check(!gate.Observe(swap_pressure,t+2s));
    check(!gate.Observe(middle,t+4s));
    for(int i=6;i<16;i+=2) check(!gate.Observe(healthy,t+i*1s));
    check(gate.Observe(healthy,t+16s));
    check(!gate.Observe(low,t+18s));
    check(!gate.Observe(healthy,t+20s));
    check(!gate.Observe(healthy,t+40s)); // gap
    check(!gate.Observe(healthy,t+39s)); // reversal
    gate.Idle(); check(!gate.Observe(healthy,t+100s));
    for(int i=102;i<110;i+=2) check(!gate.Observe(healthy,t+i*1s));
    check(gate.Observe(healthy,t+110s));
    check(!gate.Observe(std::nullopt,t+112s));
    check(!gate.Observe(HostMemorySample{hi,0,1},t+114s));
    MemoryBoostGate extreme;
    check(extreme.Observe(HostMemorySample{std::numeric_limits<uint64_t>::max(),std::numeric_limits<uint64_t>::max(),0},t));
    // Actual worker: thermal AND memory gates are sampled while active only.
    std::mutex mutex; std::condition_variable_any cv; Clock::time_point submit_time{};
    std::atomic<int> thermal{0}, memory{0}, enables{0}, disables{0}, reads{0}, thermal_reads{0};
    auto launch=[&]{return std::jthread([&](std::stop_token stop){RunTurboWorker(stop,mutex,cv,submit_time,
        [&]{++thermal_reads; return thermal.load();},[&](bool on){if(on) ++enables; else ++disables;},
        [&]()->std::optional<HostMemorySample>{++reads; if(memory==2)return std::nullopt; return memory==1?low:healthy;},300ms,20ms);});};
    auto submit=[&]{std::lock_guard guard{mutex};submit_time=Clock::now();cv.notify_one();};
    auto until=[&](auto pred){auto end=Clock::now()+3s;while(!pred() && Clock::now()<end)std::this_thread::sleep_for(1ms);check(pred());};
    auto worker=launch(); std::this_thread::sleep_for(45ms); check(reads==0 && thermal_reads==0);
    submit(); until([&]{return enables==1;}); memory=1; until([&]{return disables==1;});
    thermal=3; memory=0; for(int i=0;i<15;++i){submit();std::this_thread::sleep_for(5ms);} check(enables==1);
    worker.request_stop();worker.join(); check(reads==thermal_reads);check(disables==1);
    thermal=0;memory=2;auto unknown=launch();submit();std::this_thread::sleep_for(60ms);check(enables==1);unknown.request_stop();unknown.join();
    memory=0;thermal=3;auto hot=launch();submit();std::this_thread::sleep_for(60ms);check(enables==1);hot.request_stop();hot.join();
    thermal=0;auto good=launch();submit();until([&]{return enables==2;});good.request_stop();good.join();check(disables==2);
    std::cout<<checks<<" adaptive boost policy and worker checks passed\n";
}
