#include "frame_pacer.h"
#include <cassert>
#include <future>
#include <iostream>
#include <thread>
using P = kodama::performance::FramePacer;
using namespace std::chrono_literals;
int main() {
    const P::Time zero{};
    P::Schedule s;
    assert(!s.next(zero).wait);
    s.configure(60, false);
    const auto period = 16666666ns;
    assert(!s.next(zero).wait);
    auto d = s.next(zero + 4ms);
    assert(d.wait && d.deadline == zero + period);
    d = s.next(zero + period + 4ms);
    assert(d.wait && d.deadline == zero + period * 2);
    assert(!s.next(zero + 100ms).wait);
    d = s.next(zero + 101ms);
    assert(d.wait && d.deadline == zero + period * 7);
    s.reset();
    assert(!s.next(zero + 1s).wait);
    s.configure(120, true);
    assert(!s.next(zero).wait && !s.next(zero).wait);
    s.configure(0, false);
    assert(!s.next(zero).wait);
    bool rejected = false;
    try { s.configure(241, false); } catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);
    P p;
    p.configure(1, false);
    assert(p.wait_before_present());
    std::promise<void> entered;
    auto started = entered.get_future();
    auto f = std::async(std::launch::async, [&] {
        entered.set_value();
        return p.wait_before_present();
    });
    started.wait();
    p.suspend();
    assert(f.wait_for(500ms) == std::future_status::ready);
    assert(!f.get());
    assert(!p.wait_before_present());
    p.resume();
    assert(p.wait_before_present());
    p.configure(60, true);
    assert(p.wait_before_present());
    std::cout << "PASS: disabled, pacing, stall recovery, reset, external sync, invalid cap, lifecycle interrupt\n";
}
