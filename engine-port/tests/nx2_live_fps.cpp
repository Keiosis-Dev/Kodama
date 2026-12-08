// SPDX-License-Identifier: GPL-3.0-or-later
#include <atomic>
#include <cassert>
#include <thread>
#include <iostream>
#include <limits>
#include "common/kodama_live_fps.h"
#include "core/hle/service/nx2_present_pacer.h"
int main() {
    Settings::Kodama::LiveFpsChoice session;
    assert(session.Get()==0);
    for (int i=-100; i<=100; ++i) {
        session.Set(i);
        const int expected=i>=0 && i<=31?i:0;
        assert(session.Get()==expected);
        assert(Service::KodamaFpsLimit(session.Get(),false,0,0)==0);
        assert(Service::KodamaFpsLimit(session.Get(),true,0,0)==(expected?unsigned(expected+29):0));
        assert(Service::KodamaFpsLimit(session.Get(),true,24,0)==24);
    }
    session.Set(std::numeric_limits<int>::max()); assert(session.Get()==0);
    session.Set(std::numeric_limits<int>::min()); assert(session.Get()==0);
    std::atomic<bool> start{false};
    std::thread writer([&]{ while(!start.load()) {} for(int i=0;i<200000;++i) session.Set(i%32); });
    start.store(true);
    for(int i=0;i<200000;++i){int value=session.Get(); assert(value>=0 && value<=31);
        auto cap=Service::KodamaFpsLimit(value,true,0,0); assert(cap==0 || (cap>=30 && cap<=60));
        assert(Service::KodamaFpsLimit(value,false,0,0)==0);}
    writer.join(); session.Set(0); assert(session.Get()==0);
    std::cout << "201 input cases, 200000 concurrent reads, boundary and reset checks passed\n";
}
