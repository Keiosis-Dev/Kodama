#include "cpu_queue.h"
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>
using namespace kodama::cpu;
static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::cerr << "failed line " << __LINE__ << ": " << #x << '\n'; std::abort(); } } while (0)
int main() {
    using Q = WorkQueue<std::unique_ptr<int>>;
    auto make = [](int v) { return std::make_unique<int>(v); };
    auto put = [&](Q& q, Lane l, int v) { auto t = make(v); CHECK(q.try_submit(l,t)==Submit::accepted); CHECK(!t); };
    for (auto p : {0,1,2}) {
        bool threw=false; try { Q q(p==0?0:4,p==1?5:0,p==2?0:1); } catch(const std::invalid_argument&) { threw=true; } CHECK(threw);
    }
    Q q(5,2,2);
    put(q,Lane::optional,10); put(q,Lane::optional,11); put(q,Lane::optional,12);
    auto t=make(13); CHECK(q.try_submit(Lane::optional,t)==Submit::full && *t==13);
    put(q,Lane::required,1); put(q,Lane::required,2);
    CHECK(q.try_submit(Lane::required,t)==Submit::full && *t==13);
    CHECK(q.snapshot().peak==5);
    CHECK(**q.try_take()==1); put(q,Lane::required,3);
    CHECK(**q.try_take()==2); CHECK(**q.try_take()==10); CHECK(**q.try_take()==3);
    q.allow_optional(false); CHECK(q.try_submit(Lane::optional,t)==Submit::optional_disabled && *t==13);
    CHECK(**q.try_take()==11); CHECK(**q.try_take()==12); CHECK(!q.try_take());
    q.allow_optional(true); CHECK(q.try_submit(Lane::optional,t)==Submit::accepted && !t);
    q.close(); q.close(); t=make(99); CHECK(q.try_submit(Lane::required,t)==Submit::closed && *t==99);
    CHECK(**q.wait_take()==13); CHECK(!q.wait_take()); CHECK(q.snapshot().closed);
    Q reserve(1,1); t=make(1); CHECK(reserve.try_submit(Lane::optional,t)==Submit::full && *t==1);
    CHECK(reserve.try_submit(Lane::required,t)==Submit::accepted); CHECK(**reserve.try_take()==1);
    CHECK(optional_worker_ceiling(8,3,4,false)==4);
    CHECK(optional_worker_ceiling(4,3,8,false)==1);
    CHECK(optional_worker_ceiling(0,0,8,false)==0);
    CHECK(optional_worker_ceiling(2,4,8,false)==0);
    CHECK(optional_worker_ceiling(8,2,4,true)==0);
    CHECK(optional_worker_ceiling(8,2,0,false)==0);
    // Multiple producers and consumers, each accepted ID exactly once.
    constexpr int n=12000, producers=4;
    WorkQueue<int> stress(29,9,8);
    std::vector<std::atomic<int>> seen(n); for(auto& v:seen) v.store(0);
    std::vector<std::thread> workers, senders;
    for(int i=0;i<4;++i) workers.emplace_back([&] { while(auto job=stress.wait_take()) { if(*job<0 || *job>=n) std::abort(); ++seen[*job]; } });
    for(int p=0;p<producers;++p) senders.emplace_back([&,p] {
        for(int i=p;i<n;i+=producers) { int job=i; for(;;) { auto s=stress.try_submit(i%3 ? Lane::required:Lane::optional,job); if(s==Submit::accepted) break; if(s!=Submit::full) std::abort(); std::this_thread::yield(); } }
    });
    for(auto& th:senders) th.join();
    stress.close();
    for(auto& th:workers) th.join();
    for(auto& count:seen) CHECK(count.load()==1);
    CHECK(stress.snapshot().peak<=29); CHECK(!stress.try_take());
    // Idle workers must all exit after close, even without a job.
    WorkQueue<int> idle(4,1); std::atomic<int> exited{0}; workers.clear();
    for(int i=0;i<4;++i) workers.emplace_back([&]{ if(idle.wait_take()) std::abort(); ++exited; });
    idle.close(); for(auto& th:workers) th.join(); CHECK(exited==4);
    std::cout << checks << " checks passed\n";
}
