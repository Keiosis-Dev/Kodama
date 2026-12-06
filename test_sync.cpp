#include "app/src/main/cpp/core.hpp"
#include <cassert>
static uint32_t svc(unsigned id){return 0xd4000001u|(id<<5);}
static void put(Core& c,uint64_t a,uint32_t w){for(unsigned i=0;i<4;i++)c.memory[a+i]=uint8_t(w>>(i*8));}
static Core setup(){Core c;c.horizonTestMode=true;assert(c.mapRegion(0x1000,0x1000,5));assert(c.mapRegion(0x2000,0x4000,3));assert(c.mapStack());return c;}
static uint32_t worker(Core& c,uint64_t entry,uint64_t top){uint32_t h=0;assert(c.createThread(entry,0,top,44,0,h)==0);assert(c.startThread(h)==0);return h;}
static void args(Core& c,uint64_t ptr,uint32_t count,uint64_t timeout){c.write(1,ptr);c.write(2,count);c.write(3,timeout);}
int main(){
 // Poll, validate every handle, then block from actual instruction fetch.
 auto c=setup();auto a=worker(c,0x1100,0x3000),b=worker(c,0x1200,0x4000);
 assert(c.store(0x5000,b,4)&&c.store(0x5004,a,4));
 args(c,0x5000,2,0);assert(c.step(svc(0x18))&&c.read(0)==0xea01);
 args(c,0x6000,1,0);assert(c.step(svc(0x18))&&c.read(0)==0xe601);
 args(c,0x5000,65,0);assert(c.step(svc(0x18))&&c.read(0)==0xee01);
 assert(c.store(0x5004,Core::currentThreadHandle,4));args(c,0x5000,2,0);assert(c.step(svc(0x18))&&c.read(0)==0xe401);
 assert(c.store(0x5004,a,4));args(c,0x5000,2,100);assert(!c.step(svc(0x18))&&c.currentThread==0);
 put(c,0x1000,svc(0x18));put(c,0x1004,svc(7));put(c,0x1100,svc(10));put(c,0x1200,svc(11));
 c.pc=0x1000;args(c,0x5000,2,UINT64_MAX);c.write(19,123);c.zf=true;
 assert(c.tick()&&c.currentThread==1&&c.threads[0].state==Core::ThreadState::Waiting);
 // Closing a live handle does not invalidate a pending wait reference. Nor does editing the list.
 assert(c.closeThread(a)==0);assert(c.store(0x5004,0,4));
 assert(c.tick()&&c.currentThread==2);assert(c.tick()&&c.currentThread==0);
 assert(c.pc==0x1004&&c.read(0)==0&&c.read(1)==1&&c.read(19)==123&&c.zf);
 assert(c.tick()&&c.halted);
 // Waiting threads preserve stack ownership; another thread may cancel the wait.
 auto d=setup();auto h=worker(d,0x1100,0x3000),target=worker(d,0x1200,0x4000);
 assert(d.store(0x5000,target,4));d.schedule(false);assert(d.currentThread==1);
 args(d,0x5000,1,UINT64_MAX);assert(d.step(svc(0x18))&&d.currentThread==2);
 assert(d.findThread(h)->state==Core::ThreadState::Waiting);
 uint32_t duplicate=0;assert(d.createThread(0x1000,0,0x3000,44,0,duplicate)!=0);
 d.write(0,h);assert(d.step(svc(0x19))&&d.read(0)==0);d.schedule(false);d.schedule(false);
 assert(d.currentThread==1&&d.read(0)==0xec01&&d.read(1)==0x5000);
 // Exited handles signal immediately; invalid handles still take precedence.
 d.schedule(false);assert(d.currentThread==2);d.schedule(true);assert(d.currentThread==0);
 args(d,0x5000,1,0);assert(d.step(svc(0x18))&&d.read(0)==0&&d.read(1)==0);
 assert(d.store(0x5004,0,4));args(d,0x5000,2,0);assert(d.step(svc(0x18))&&d.read(0)==0xe401);
 // No runnable threads is a distinct diagnostic, not successful process exit.
 auto e=setup();args(e,0,0,UINT64_MAX);assert(e.step(svc(0x18))&&e.stalled&&!e.halted&&!e.tick());
 // A blocked worker's heap-backed stack prevents heap shrinking.
 Core f(8*Core::heapGranule);f.horizonTestMode=true;assert(f.mapRegion(0x1000,0x1000,5));assert(f.mapStack());
 assert(f.setHeapSize(Core::heapGranule)==0);auto top=f.heapBase+Core::heapGranule;
 worker(f,0x1100,top);f.schedule(false);args(f,0,0,UINT64_MAX);assert(f.step(svc(0x18))&&f.currentThread==0);
 assert(f.setHeapSize(0)!=0);
}
