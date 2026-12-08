#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <iostream>
static uint32_t svc(unsigned n){return 0xd4000001u|(n<<5);}
static uint32_t call(Core& c,unsigned n,uint32_t h){c.write(0,h);assert(c.step(svc(n)));return uint32_t(c.read(0));}
static Core setup(){Core c;c.horizonTestMode=true;assert(c.mapRegion(0x1000,0x1000,5));assert(c.mapRegion(0x2000,0x5000,3));assert(c.mapStack());return c;}
static void args(Core& c,uint32_t count,uint64_t timeout){c.write(1,0x6000);c.write(2,count);c.write(3,timeout);}
static std::pair<uint32_t,uint32_t> create(Core& c){assert(c.step(svc(0x45))&&c.read(0)==0);return {uint32_t(c.read(1)),uint32_t(c.read(2))};}
static uint32_t worker(Core& c,uint64_t top){uint32_t h=0;assert(c.createThread(0x1100,0,top,44,0,h)==0);assert(c.startThread(h)==0);return h;}
int main(){
 auto c=setup();auto [w,r]=create(c);assert(w!=r&&w&&r);
 assert(c.store(0x6000,r,4));args(c,1,0);assert(c.step(svc(0x18))&&c.read(0)==0xea01);
 assert(call(c,0x11,r)==0xe401);assert(call(c,0x17,r)==0xfa01);assert(call(c,0x17,w)==0xe401);
 assert(call(c,0x11,w)==0);for(int i=0;i<2;++i){args(c,1,0);assert(c.step(svc(0x18))&&c.read(0)==0&&c.read(1)==0);}
 assert(c.store(0x6004,w,4));args(c,2,0);assert(c.step(svc(0x18))&&c.read(0)==0xe401);
 assert(call(c,0x12,w)==0);assert(call(c,0x12,r)==0);assert(call(c,0x11,w)==0);assert(call(c,0x17,r)==0);assert(call(c,0x17,r)==0xfa01);
 // Two waiters wake on one event, with the index of each wait list preserved.
 auto h1=worker(c,0x3000),h2=worker(c,0x4000);assert(c.store(0x6000,h2,4));assert(c.store(0x6004,r,4));
 c.pc=0x1000;assert(c.store(0x6008,r,4));for(unsigned i=0;i<4;++i)c.memory[0x1000+i]=uint8_t(svc(0x18)>>(8*i));
 args(c,2,UINT64_MAX);assert(c.tick()&&c.currentThread==1);
 args(c,2,UINT64_MAX);assert(c.step(svc(0x18))&&c.currentThread==2);
 assert(c.findThread(h1)->state==Core::ThreadState::Waiting);
 // Close readable handle after registration; stored object IDs remain valid.
 assert(call(c,0x16,r)==0);assert(call(c,0x11,w)==0);assert(c.threads[0].state==Core::ThreadState::Runnable);assert(c.findThread(h1)->state==Core::ThreadState::Runnable);
 c.schedule(false);assert(c.currentThread==0&&c.pc==0x1004&&c.read(0)==0&&c.read(1)==1);
 c.schedule(false);assert(c.currentThread==1&&c.read(0)==0&&c.read(1)==1);
 assert(call(c,0x16,w)==0);assert(call(c,0x11,w)==0xe401);
 // Slot reuse cannot wake an old pending wait, even when both handles close.
 auto d=setup();auto [dw,dr]=create(d);auto dh=worker(d,0x3000);assert(d.store(0x6000,dr,4));d.schedule(false);args(d,1,UINT64_MAX);assert(d.step(svc(0x18))&&d.currentThread==0);
 assert(call(d,0x16,dw)==0&&call(d,0x16,dr)==0);auto [nw,nr]=create(d);assert(nw!=dw&&nr!=dr);assert(call(d,0x11,nw)==0);assert(d.findThread(dh)->state==Core::ThreadState::Waiting);
 assert(call(d,0x19,dh)==0);d.schedule(false);assert(d.read(0)==0xec01);
 // Bounded capacity, atomic allocation failure, and repeated slot reuse.
 auto e=setup();std::array<std::pair<uint32_t,uint32_t>,16> handles;for(auto& p:handles)p=create(e);
 e.write(1,123);e.write(2,456);assert(e.step(svc(0x45))&&e.read(0)==0xd001&&e.read(1)==123&&e.read(2)==456);
 for(auto p:handles){assert(call(e,0x16,p.first)==0);assert(call(e,0x16,p.second)==0);}
 uint32_t prev=0;for(int i=0;i<1000;++i){auto [a,b]=create(e);assert(a>prev&&b>a);prev=b;assert(call(e,0x11,a)==0);assert(call(e,0x16,a)==0);assert(call(e,0x16,b)==0);}
 e.nextThreadHandle=0x7ffffffe;assert(e.step(svc(0x45))&&e.read(0)==0xd001);
 Core off;assert(!off.step(svc(0x45)));
 std::cout<<"event synchronization checks passed\n";
}
