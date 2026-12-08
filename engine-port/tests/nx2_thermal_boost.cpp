// SPDX-License-Identifier: GPL-3.0-or-later
#include "video_core/renderer_vulkan/kodama_thermal_boost.h"
#include <atomic>
#include <cassert>
#include <iostream>
#include <thread>
#include <vector>
using namespace Vulkan::Kodama;
using namespace std::chrono_literals;

int main() {
    const auto t = Clock::time_point{} + 100s;
    unsigned checks = 0;
    auto check = [&](bool value) { assert(value); ++checks; };
    for (int status = -2; status < 12; ++status) {
        ThermalBoostGate gate;
        check(gate.Observe(status, t) == (status >= 0 && status <= 2));
    }
    ThermalBoostGate gate;
    check(gate.Observe(0, t));
    check(!gate.Observe(3, t+1s));
    for (int i = 2; i < 12; i += 2) check(!gate.Observe(1,t+i*1s));
    check(gate.Observe(0,t+12s));
    check(!gate.Observe(-1,t+13s));
    check(!gate.Observe(0,t+14s));
    check(!gate.Observe(2,t+16s));
    check(!gate.Observe(0,t+18s));
    check(!gate.Observe(0,t+30s)); // stale observations don't count as cooling
    check(!gate.Observe(0,t+29s)); // reversed timestamps reset cooldown
    for (int i=31;i<39;i+=2) check(!gate.Observe(0,t+i*1s));
    check(gate.Observe(0,t+39s));
    check(!gate.Observe(6,t+40s));
    check(!gate.Observe(0,t+42s));
    gate.Idle();
    check(!gate.Observe(0,t+100s));
    for (int i=102;i<110;i+=2) check(!gate.Observe(0,t+i*1s));
    check(gate.Observe(0,t+110s));

    std::mutex lock;
    std::condition_variable_any cv;
    Clock::time_point submission{};
    std::atomic<int> status{0}, reads{0}, enables{0}, disables{0};
    auto start = [&] {
        return std::jthread([&](std::stop_token stop) {
            RunTurboWorker(stop, lock, cv, submission, [&]{ ++reads; return status.load(); },
                           [&](bool on){ if(on) ++enables; else ++disables; },
                           [] { return HostMemorySample{2*1024*1024,0,0}; }, 300ms, 20ms);
        });
    };
    auto submit = [&] { std::lock_guard guard{lock}; submission=Clock::now(); cv.notify_one(); };
    auto until = [&](auto pred) { const auto end=Clock::now()+3s;
        while(!pred() && Clock::now()<end) std::this_thread::sleep_for(1ms);
        check(pred());
    };
    auto worker=start();
    std::this_thread::sleep_for(40ms);
    check(reads==0 && enables==0 && disables==0);
    submit(); until([&]{return enables==1;});
    for(int i=0;i<1000;++i) submit();
    check(enables==1);
    until([&]{return disables==1;}); // idle releases boost
    auto idle_reads=reads.load();
    std::this_thread::sleep_for(50ms);
    check(reads==idle_reads);
    submit(); until([&]{return enables==2;});
    status=3; until([&]{return disables==2;});
    status=0; for(int i=0;i<20;++i){submit();std::this_thread::sleep_for(5ms);}
    check(enables==2 && disables==2); // hysteresis prevents flapping
    worker.request_stop(); worker.join(); check(disables==2);
    // Stop with boost still enabled; teardown releases it exactly once.
    auto second=start(); submit(); until([&]{return enables==3;});
    second.request_stop(); second.join(); check(disables==3);
    std::cout << checks << " thermal policy and worker checks passed\n";
}
