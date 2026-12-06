#include "app/src/main/cpp/core.hpp"
#include <cassert>
static uint32_t svc(unsigned id){return 0xd4000001u|(id<<5);}
static void put(Core& c,uint64_t a,uint32_t w){for(unsigned i=0;i<4;i++)c.memory[a+i]=uint8_t(w>>(i*8));}
int main(){
 Core c(8*Core::heapGranule);c.horizonTestMode=true;
 assert(c.mapRegion(0x1000,0x1000,Core::Read|Core::Execute));
 assert(c.mapRegion(0x2000,0x2000,Core::Read|Core::Write));assert(c.mapStack());
 // Main and worker execute via fetch, not direct calls to schedule.
 put(c,0x1000,svc(8));put(c,0x1004,svc(9));put(c,0x1008,svc(11));
 put(c,0x100c,svc(11));put(c,0x1010,svc(7));
 put(c,0x1100,0xd2862002); // movz x2, #0x3100
 put(c,0x1104,0xf9000040); // str x0,[x2]
 put(c,0x1108,svc(11));put(c,0x110c,svc(10));
 c.pc=0x1000;c.write(1,0x1100);c.write(2,42);c.write(3,0x3000);c.write(4,44);c.write(5,0xfffffffeu);
 assert(c.tick()&&c.read(0)==0);auto h=uint32_t(c.read(1));assert(h>=0x100);
 auto t=c.findThread(h);assert(t&&t->state==Core::ThreadState::Created);
 c.write(0,h);assert(c.tick()&&c.read(0)==0);
 c.write(0,0);c.write(19,0xabc);c.zf=true;assert(c.tick()&&c.pc==0x1100&&c.sp==0x3000&&c.read(0)==42&&!c.zf);
 assert(c.tick()&&c.read(2)==0x3100);assert(c.tick());uint64_t val=0;assert(c.load(0x3100,val,8)&&val==42);
 c.write(0,0);c.write(19,0xdef);c.nf=true;assert(c.tick()&&c.pc==0x100c&&c.read(19)==0xabc&&c.zf&&!c.nf);
 assert(c.tick()&&c.pc==0x110c&&c.read(19)==0xdef&&c.nf);
 assert(c.tick()&&c.pc==0x1010&&c.currentThread==0&&t->state==Core::ThreadState::Exited);
 c.write(1,h);assert(c.step(svc(0x25))&&c.read(0)==0&&c.read(1)==t->id);
 c.write(0,h);assert(c.step(svc(0x16))&&c.read(0)==0&&!c.findThread(h));
 assert(c.tick()&&c.halted);
 Core d(8*Core::heapGranule);d.horizonTestMode=true;assert(d.mapRegion(0x1000,0x1000,5));assert(d.mapStack());
 assert(d.setHeapSize(Core::heapGranule)==0);auto top=d.heapBase+Core::heapGranule;uint32_t h2=0,h3=0;
 assert(d.createThread(0x1001,0,top,44,0,h2)!=0);assert(d.createThread(0x1000,0,top,64,0,h2)!=0);
 assert(d.createThread(0x1000,0,top,44,4,h2)!=0);assert(d.createThread(0x1000,0,d.memory.size(),44,0,h2)!=0);
 assert(d.createThread(0x1000,0,top,44,0,h2)==0);assert(d.createThread(0x1000,0,top,44,0,h3)!=0);
 assert(d.setHeapSize(0)!=0);assert(d.startThread(h2)==0&&d.startThread(h2)!=0);assert(d.closeThread(h2)==0);
 assert(d.setHeapSize(0)!=0&&!d.findThread(h2));d.schedule(false);d.schedule(true);assert(d.currentThread==0);assert(d.setHeapSize(0)==0);
 assert(d.setHeapSize(Core::heapGranule)==0);assert(d.createThread(0x1000,0,top,44,0,h3)==0&&h3!=h2);
 assert(d.closeThread(h3)==0);d.write(0,1);assert(!d.step(svc(11)));
 d.write(1,Core::currentThreadHandle);assert(d.step(svc(0x25))&&d.read(0)==0&&d.read(1)==1);
 assert(d.step(svc(10))&&d.halted);
}
