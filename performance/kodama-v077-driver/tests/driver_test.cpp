#include "driver_policy.h"
#include <cstdlib>
#include <iostream>
using namespace kodama::driver;
#define CHECK(x) do { if (!(x)) { std::cerr << "Failed line " << __LINE__ << ": " << #x << '\n'; std::abort(); } } while(false)
int main() {
    Workload w{"title-a", "rev1", "renderer1", 0x5143, 42, 3, 0b101, true};
    Candidate sys{"system-build", Kind::system, w.vendor, w.device, true, true, 0b111, 3};
    Candidate custom{"custom-build", Kind::custom, w.vendor, w.device, true, true, 0b111, 3};
    Rule prefer{w.title,w.revision,w.renderer_build,custom.build_id,w.vendor,w.device,Verdict::prefer};
    auto avoid = prefer; avoid.verdict = Verdict::avoid;
    {Session s(w); CHECK(s.select({custom,sys},{})->build_id == sys.build_id); CHECK(!s.select({sys},{}));}
    {Session s(w); CHECK(s.select({sys,custom},{prefer})->build_id == custom.build_id);
     CHECK(!s.report_failure_after_teardown(Failure::device_lost,false)); CHECK(s.active());
     CHECK(s.report_failure_after_teardown(Failure::device_lost,true)); CHECK(s.session_quarantine().count(key(w,custom)) == 1);
     CHECK(s.select({custom,sys},{prefer})->build_id == sys.build_id);
     CHECK(s.report_failure_after_teardown(Failure::initialization,true)); CHECK(!s.select({sys,custom},{prefer}));}
    {Session s(w); CHECK(s.select({sys,custom},{prefer,avoid})->build_id == sys.build_id);}
    {auto off=w; off.allow_custom=false; Session s(off); CHECK(s.select({custom,sys},{prefer})->build_id == sys.build_id);}
    {auto other=w; other.revision="rev2"; Session s(other); CHECK(s.select({custom,sys},{prefer})->build_id == sys.build_id);}
    {auto other=w; other.renderer_build="renderer2"; Session s(other); CHECK(s.select({custom,sys},{prefer})->build_id == sys.build_id);}
    {auto updated=custom; updated.build_id="custom-new"; Session s(w); CHECK(s.select({updated,sys},{prefer})->build_id == sys.build_id);}
    {Session s(w,{key(w,custom)}); CHECK(s.select({sys,custom},{prefer})->build_id == sys.build_id);}
    {auto other=w; other.title="title-b"; Session s(other,{key(w,sys)}); CHECK(s.select({sys},{}));}
    {auto bad=custom; bad.trusted=false; Session s(w); CHECK(s.select({bad,sys},{prefer})->build_id == sys.build_id);}
    {auto bad=custom; bad.probe_passed=false; Session s(w); CHECK(s.select({bad,sys},{prefer})->build_id == sys.build_id);}
    {auto bad=custom; bad.capabilities=0b001; Session s(w); CHECK(s.select({bad,sys},{prefer})->build_id == sys.build_id);}
    {auto bad=custom; bad.device++; Session s(w); CHECK(s.select({bad,sys},{prefer})->build_id == sys.build_id);}
    {auto bad=custom; bad.vendor++; Session s(w); CHECK(s.select({bad,sys},{prefer})->build_id == sys.build_id);}
    {auto bad=custom; bad.api_version=2; Session s(w); CHECK(s.select({bad,sys},{prefer})->build_id == sys.build_id);}
    {Session s(w); CHECK(!s.select({sys,sys},{}));}
    {Session s(w); CHECK(!s.select({custom},{}));}
    {Session s(w); CHECK(s.select({sys,custom},{prefer})); CHECK(!s.report_failure_after_teardown(Failure::out_of_memory,true)); CHECK(s.session_quarantine().empty()); CHECK(!s.select({sys,custom},{prefer}));}
    {Session s(w); CHECK(s.select({sys},{})); CHECK(!s.report_failure_after_teardown(Failure::unrelated,true)); CHECK(s.session_quarantine().empty()); CHECK(!s.select({sys},{}));}
    {Session s(w); CHECK(s.select({sys},{})); s.finish_after_teardown(); CHECK(!s.select({custom},{prefer}));}
    {Session s(w); auto second=sys; second.build_id="aaa"; CHECK(s.select({sys,second},{})->build_id=="aaa");}
    {Session s(w); auto both=prefer; both.driver_build=sys.build_id; CHECK(s.select({custom,sys},{prefer,both})->build_id==sys.build_id);}
    {auto invalid=w; invalid.title.clear(); Session s(invalid); CHECK(!s.select({sys},{}));}
    std::cout << "23 driver-policy scenarios passed\n";
}
