#include "thermal_policy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace kodama::thermal;
static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::cerr << "Failed line " << __LINE__ << ": " << #x << '\n'; std::exit(1); } } while(0)
int main() {
    Policy p;
    CHECK(!p.advice().telemetry_available);
    CHECK(!p.advice().allow_optional_precompile);
    CHECK(p.advice().render_scale_percent == 100);
    CHECK(p.observe(0,0).allow_optional_precompile);
    CHECK(!p.observe(1,1).allow_optional_precompile);
    CHECK(p.advice().allow_optional_prefetch);
    CHECK(!p.observe(2,2).allow_optional_prefetch);
    CHECK(p.observe(3,3).level == Level::severe);
    CHECK(p.advice().render_scale_percent == 100);
    CHECK(p.observe(4,4).request_pause);
    CHECK(!p.acknowledge_resume(4));
    CHECK(p.observe(5,5).request_pause);
    CHECK(p.observe(6,6).request_pause);
    CHECK(!p.observe(7,7).telemetry_available);
    CHECK(p.advice().request_pause);
    CHECK(!p.observe(8,-1).telemetry_available);
    CHECK(p.observe(9,0).level == Level::critical);
    CHECK(p.observe(10009,0).level == Level::critical);
    CHECK(p.observe(20009,0).level == Level::critical);
    CHECK(p.observe(30009,0).level == Level::severe);
    CHECK(p.observe(40009,0).level == Level::severe);
    CHECK(p.observe(50009,0).level == Level::severe);
    CHECK(p.observe(60009,0).level == Level::severe);
    CHECK(p.observe(70009,0).level == Level::moderate);
    for (std::uint64_t t=80009;t<=110009;t+=10000) p.observe(t,0);
    CHECK(p.advice().level == Level::light);
    CHECK(p.advice().resume_permitted);
    CHECK(p.advice().request_pause);
    CHECK(!p.acknowledge_resume(130009)); // stale
    CHECK(!p.acknowledge_resume(110008)); // backwards
    CHECK(p.acknowledge_resume(110009));
    CHECK(!p.advice().request_pause);
    CHECK(!p.acknowledge_resume(110009));
    Policy q({30,15,true});
    CHECK(q.observe(0,2).render_scale_percent == 90);
    CHECK(q.observe(1,3).render_scale_percent == 75);
    CHECK(q.observe(2,0).level == Level::severe);
    CHECK(q.observe(50,0).level == Level::severe); // gap breaks cooling
    CHECK(q.observe(60,0).level == Level::severe);
    CHECK(q.observe(60,0).level == Level::severe); // no elapsed time
    CHECK(q.observe(59,4).level == Level::severe); // stale observation ignored
    CHECK(q.observe(70,std::nullopt).level == Level::severe);
    CHECK(q.observe(80,0).level == Level::severe);
    CHECK(q.observe(90,0).level == Level::severe);
    CHECK(q.observe(100,3).level == Level::severe); // heating resets cooldown
    CHECK(q.observe(110,0).level == Level::severe);
    q.invalidate();
    CHECK(!q.advice().telemetry_available);
    CHECK(q.observe(120,0).level == Level::severe);
    CHECK(q.observe(130,0).level == Level::severe);
    CHECK(q.observe(140,0).level == Level::severe);
    CHECK(q.observe(150,0).level == Level::moderate);
    CHECK(q.advice().render_scale_percent == 90);
    CHECK(q.observe(151,4).request_pause); // escalate immediately
    q.invalidate();
    CHECK(!q.acknowledge_resume(152));
    CHECK(q.advice().request_pause);
    Policy edge({0,0,true});
    auto max = std::numeric_limits<std::uint64_t>::max();
    CHECK(edge.observe(max-2,1).level == Level::light);
    CHECK(edge.observe(max-1,0).level == Level::light);
    CHECK(edge.observe(max,0).level == Level::normal);
    std::cout << checks << " checks passed\n";
}
