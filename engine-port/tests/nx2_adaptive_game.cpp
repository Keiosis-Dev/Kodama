// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>
#include "video_core/renderer_vulkan/kodama_auto_boost.h"
#include "video_core/renderer_vulkan/kodama_thermal_boost.h"
#include "audio_core/sink/kodama_pcm_diagnostics.h"
using namespace std::chrono_literals;
int main() {
    using Vulkan::Kodama::AutoBoostGate;
    using Vulkan::Kodama::Clock;
    auto now = Clock::time_point{};
    AutoBoostGate gate;
    std::uint64_t wait{};
    assert(!gate.Observe(now, wait));
    for(int i=0;i<10;++i) { now+=2s; wait+=100'000'000; assert(!gate.Observe(now,wait)); }
    for(int i=0;i<3;++i) { now+=2s; wait+=600'000'000; assert(gate.Observe(now,wait)==(i==2)); }
    // Do not oscillate when a boost reduces pressure.
    for(int i=0;i<10;++i) { now+=2s; assert(gate.Observe(now,wait)); }
    now+=10s; assert(!gate.Observe(now,wait));
    for(int i=0;i<3;++i) { now+=2s; wait+=600'000'000; assert(gate.Observe(now,wait)==(i==2)); }
    gate.Idle(); assert(!gate.Observe(now,wait));
    now+=2s; assert(!gate.Observe(now,0)); // counter reset
    for(int i=0;i<20;++i) { now+=2s; wait=(i%2==0?600'000'000:100'000'000)+ (i==0?0:wait); assert(!gate.Observe(now,wait)); }
    // Per-game gate instances do not share learned state.
    AutoBoostGate other; assert(!other.Observe(now,wait));
    // Validate every possible partial read, across several channel counts.
    unsigned pcm_cases=0;
    for(std::size_t channels: {1,2,6}) {
        for(std::size_t frames=1;frames<=64;++frames) {
            for(std::size_t copied=0;copied<=frames*channels+1;++copied) {
                std::vector<std::int16_t> data(frames*channels, 123);
                const auto real=AudioCore::Sink::Kodama::PadShortPcmRead(data,copied,channels);
                assert(real==std::min(copied, data.size())/channels);
                for(std::size_t i=0;i<data.size();++i) assert(data[i]==(i<real*channels?123:0));
                ++pcm_cases;
            }
        }
    }
    // Exercise the exact existing worker with the new demand callback. Thermal/memory
    // still take precedence, and stop releases an enabled boost.
    std::mutex mutex; std::condition_variable_any cv;
    auto last=Clock::now(); std::atomic<bool> requested{false}, boosted{false};
    std::atomic<int> thermal{0}; std::atomic<unsigned> samples{0};
    std::jthread worker([&](std::stop_token stop){
        Vulkan::Kodama::RunTurboWorker(stop,mutex,cv,last,
            [&]{return thermal.load();},[&](bool b){boosted=b;},
            []{return std::optional{Vulkan::Kodama::HostMemorySample{4'000'000,0,0}};},
            10s, 5ms, [&](bool idle){ if(!idle) ++samples; return requested.load(); });
    });
    auto await=[&](auto condition){auto until=Clock::now()+2s;while(!condition()&&Clock::now()<until)std::this_thread::sleep_for(1ms);assert(condition());};
    await([&]{return samples.load()>=2;});assert(!boosted.load());
    requested=true;await([&]{return boosted.load();});
    thermal=3;await([&]{return !boosted.load();});
    worker.request_stop(); cv.notify_all(); worker.join(); assert(!boosted.load());
    std::cout<<"Adaptive gate, optional worker demand and "<<pcm_cases<<" PCM short-read cases passed\n";
}
