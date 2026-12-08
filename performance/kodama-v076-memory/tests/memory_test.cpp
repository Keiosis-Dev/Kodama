#include "memory_budget.h"
#include <cstdlib>
#include <iostream>
using namespace kodama::memory;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAILED line " << __LINE__ << ": " << #x << '\n'; std::exit(1); } } while(0)
int main() {
    Controller p;
    Sample s{true,2048*MiB,1000*MiB,200*MiB,150*MiB,Pressure::Normal};
    auto d=p.update(s);
    CHECK(d.pressure==Pressure::Normal && d.cache_target==512*MiB && d.safe_reclaim==0);
    CHECK(p.admit_optional(s,d,312*MiB)); CHECK(!p.admit_optional(s,d,313*MiB));
    CHECK(!p.admit_optional(s,d,0));
    s.heap_usage=1700*MiB; d=p.update(s);
    CHECK(d.pressure==Pressure::Elevated && d.cache_target==256*MiB);
    CHECK(d.requested_reclaim==1700*MiB-pct(2048*MiB,80));
    CHECK(!p.admit_optional(s,d,MiB));
    s.heap_usage=2000*MiB; d=p.update(s);
    CHECK(d.pressure==Pressure::Critical && d.cache_target==0 && d.safe_reclaim==150*MiB);
    CHECK(d.requested_reclaim==2000*MiB-pct(2048*MiB,80)); // overlap not summed
    s.heap_usage=1000*MiB;
    for(int i=0;i<3;i++) CHECK(p.update(s).pressure==Pressure::Critical);
    CHECK(p.update(s).pressure==Pressure::Normal);
    s.os_pressure=Pressure::Critical; CHECK(p.update(s).pressure==Pressure::Critical);
    s.os_pressure=Pressure::Normal; p.update(s); p.update(s);
    s.heap_usage=1600*MiB; CHECK(p.update(s).pressure==Pressure::Critical); // reset recovery
    s.heap_usage=1000*MiB; for(int i=0;i<3;i++) CHECK(p.update(s).pressure==Pressure::Critical);
    CHECK(p.update(s).pressure==Pressure::Normal);
    Sample unknown{false,0,0,32*MiB,32*MiB,Pressure::Normal};
    d=p.update(unknown); CHECK(d.cache_target==128*MiB && p.admit_optional(unknown,d,96*MiB));
    CHECK(!p.admit_optional(unknown,d,97*MiB));
    unknown.budget_valid=true; CHECK(p.update(unknown).cache_target==128*MiB); // zero budget fallback
    unknown.cache_bytes=200*MiB; unknown.reclaimable_bytes=20*MiB;
    d=p.update(unknown); CHECK(d.requested_reclaim==72*MiB && d.safe_reclaim==20*MiB);
    unknown.reclaimable_bytes=0; CHECK(p.update(unknown).safe_reclaim==0);
    s={true,1000*MiB,790*MiB,0,0,Pressure::Normal}; d=p.update(s);
    CHECK(p.admit_optional(s,d,10*MiB) && !p.admit_optional(s,d,11*MiB));
    s.os_pressure=Pressure::Elevated; CHECK(!p.admit_optional(s,d,MiB));
    std::vector<CacheEntry> entries={{4,30,2,5,false},{3,20,2,5,false},{2,100,0,6,false},{1,100,0,1,true},{5,0,0,1,false}};
    auto e=choose_evictions(entries,5,40); CHECK(e.bytes==50 && e.ids==std::vector<std::uint64_t>({3,4}));
    CHECK(choose_evictions(entries,4,100).ids.empty()); CHECK(choose_evictions(entries,5,0).ids.empty());
    CHECK(choose_evictions(entries,5,1).ids==std::vector<std::uint64_t>({3}));
    CHECK(choose_evictions(entries,6,1).ids==std::vector<std::uint64_t>({2}));
    constexpr auto max=std::numeric_limits<Bytes>::max();
    CHECK(pct(max,100)==max && pct(max,0)==0 && sat_add(max,1)==max && sat_sub(0,max)==0);
    CHECK(choose_evictions({{1,max-1,1,0,false},{2,4,2,0,false}},0,max).bytes==max);
    bool threw=false; try { Config c; c.recovery_samples=0; Controller bad(c); } catch(const std::invalid_argument&) { threw=true; } CHECK(threw);
    std::cout << "All memory policy checks passed\n";
}
