#include "adaptive_controller.h"
#include "frame_pacer.h"
#include "driver_policy.h"
#include "pipeline_cache.h"
#include <iostream>
#include <cstdlib>
using namespace kodama;
unsigned checks=0;
#define CHECK(x) do { ++checks; if (!(x)) { std::cerr << "failure line " << __LINE__ << ": " << #x << '\n'; std::exit(1); } } while(0)
int main() {
    adaptive::Config cfg; cfg.thermal_settings.recovery_ms=10;
    cfg.thermal_settings.max_sample_gap_ms=30; cfg.memory_max_age_ms=20;
    cfg.memory_settings.recovery_samples=3;
    adaptive::Controller c(cfg);
    memory::Sample m{true,1024*memory::MiB,400*memory::MiB,64*memory::MiB,32*memory::MiB,memory::Pressure::Normal};
    CHECK(!c.decision().optional_precompile);
    c.set_active(0,true); c.set_available_cpus(0,8); c.observe_thermal(0,0);
    CHECK(!c.decision().telemetry_fresh);
    c.observe_memory(0,m); auto d=c.decision();
    CHECK(d.telemetry_fresh && d.optional_precompile && d.optional_prefetch);
    CHECK(d.optional_workers==2 && d.render_scale_percent==100);
    CHECK(c.admit_optional_cache(0,m,1));
    auto projected=m; projected.heap_usage=900*memory::MiB;
    CHECK(!c.admit_optional_cache(0,projected,1));
    c.observe_thermal(1,2); CHECK(!c.decision().optional_precompile && !c.decision().optional_prefetch);
    CHECK(c.decision().render_scale_percent==100);
    c.observe_thermal(2,4); CHECK(c.decision().pause_requested);
    CHECK(!c.acknowledge_resume(2));
    c.observe_thermal(3,0); c.observe_thermal(13,0); c.observe_thermal(14,0); c.observe_thermal(24,0);
    c.observe_thermal(25,0); c.observe_thermal(35,0); CHECK(c.decision().resume_permitted);
    CHECK(c.decision().pause_requested && !c.decision().optional_precompile);
    CHECK(c.acknowledge_resume(35)); CHECK(!c.decision().pause_requested);
    CHECK(!c.decision().telemetry_fresh); // memory is stale
    c.observe_thermal(36,0); c.observe_thermal(46,0); c.observe_memory(46,m);
    CHECK(c.decision().optional_precompile);
    auto high=m; high.heap_usage=990*memory::MiB;
    c.observe_memory(47,high); d=c.decision();
    CHECK(!d.optional_prefetch && !d.optional_cache_growth && d.optional_workers==0);
    CHECK(d.reclaim_bytes==32*memory::MiB);
    CHECK(!c.admit_optional_cache(47,m,1));
    cpu::WorkQueue<int> q(8,2); c.apply_optional_gate(q,false); int item=7;
    CHECK(q.try_submit(cpu::Lane::optional,item)==cpu::Submit::optional_disabled);
    CHECK(q.try_submit(cpu::Lane::required,item)==cpu::Submit::accepted);
    CHECK(q.try_take().value()==7);
    c.observe_memory(48,m); c.observe_memory(48,m); c.tick(49); c.tick(50);
    CHECK(!c.decision().optional_prefetch); // duplicate and ticks not recovery samples
    c.observe_memory(50,m); CHECK(!c.decision().optional_prefetch);
    c.observe_memory(51,m); CHECK(c.decision().optional_prefetch);
    c.apply_optional_gate(q,false); CHECK(q.try_submit(cpu::Lane::optional,item)==cpu::Submit::accepted);
    c.set_available_cpus(52,4); CHECK(!c.decision().optional_prefetch && !c.decision().optional_cache_growth);
    c.set_available_cpus(53,8); CHECK(c.decision().optional_prefetch);
    CHECK(!c.tick(74).telemetry_fresh && c.decision().reclaim_bytes==0);
    c.observe_memory(75,m); CHECK(c.decision().telemetry_fresh);
    c.tick(78); CHECK(!c.decision().telemetry_fresh);
    c.observe_thermal(77,0); CHECK(!c.decision().telemetry_fresh); // out of order
    c.observe_thermal(79,0); CHECK(c.decision().telemetry_fresh);
    c.observe_thermal(80,99); CHECK(!c.decision().telemetry_fresh);
    c.observe_thermal(81,4); c.set_active(82,false);
    CHECK(c.decision().pause_requested && !c.decision().resume_permitted);
    c.set_active(83,true); CHECK(c.decision().pause_requested && !c.acknowledge_resume(83));
    c.observe_memory(83,m); CHECK(!c.decision().optional_prefetch);
    adaptive::Config opt=cfg; opt.thermal_settings.allow_resolution_adjustment=true;
    adaptive::Controller c2(opt); c2.set_active(0,true); c2.observe_thermal(0,3);
    CHECK(c2.decision().render_scale_percent==75);
    adaptive::Controller c3(cfg); c3.set_active(0,true); c3.set_available_cpus(0,8);
    c3.observe_thermal(0,0); c3.observe_memory(0,high); c3.observe_memory(1,m); c3.observe_memory(2,m);
    c3.observe_thermal(25,0); c3.observe_memory(25,m);
    CHECK(!c3.decision().optional_prefetch); // gap resets recovery streak
    c3.observe_memory(26,m); c3.set_active(27,false); c3.set_active(28,true);
    c3.observe_thermal(28,0); c3.observe_memory(28,m);
    CHECK(!c3.decision().optional_prefetch); // lifecycle resets recovery streak
    c3.observe_memory(29,m); c3.observe_memory(30,m); CHECK(c3.decision().optional_prefetch);
    std::cout << checks << " adaptive checks passed\n";
}
