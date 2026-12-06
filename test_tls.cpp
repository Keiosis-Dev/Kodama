#include "app/src/main/cpp/core.hpp"
#include <cassert>
static uint32_t svc(unsigned id){return 0xd4000001u|(id<<5);}
static uint64_t get(Core& c,uint64_t a,unsigned n=4){uint64_t v=0;assert(c.load(a,v,n));return v;}
static void request(Core& c,uint32_t cmd,bool pid,unsigned words,uint64_t payload=0){
 auto a=c.threadLocalAddress(c.currentThread);std::fill_n(c.memory.begin()+a,Core::ipcSize,0);
 assert(c.store(a,4,4)&&c.store(a+4,words|(pid?0x80000000u:0),4));
 if(pid)assert(c.store(a+8,1,4));
 auto p=a+(pid?32:16);assert(c.store(p,0x49434653,4)&&c.store(p+8,cmd,4)&&c.store(p+16,payload,8));
}
static uint64_t send(Core& c,uint32_t h){c.write(0,h);assert(c.step(svc(0x21)));return c.read(0);}
int main(){
 Core c(Core::maxMemory);c.horizonTestMode=true;
 assert(c.mapRegion(0x1000,4096,5)&&c.mapRegion(0x2000,8192,3)&&c.mapStack());
 assert(!c.step(0xd53bd061));assert(c.enableThreadLocal()&&c.enableThreadLocal());
 // Fetch real MRS instruction from executable memory.
 const uint32_t mrs=0xd53bd061;for(unsigned i=0;i<4;i++)c.memory[0x1000+i]=uint8_t(mrs>>(8*i));
 c.pc=0x1000;assert(c.tick());auto main=c.read(1);assert(main==c.tlrBase+0x200);
 assert(c.store(main+0x100,0xdeadbeef,4));
 assert(c.store(0x2000,0x003a6d73,4));uint32_t sm=0;assert(c.connectPort(0x2000,sm)==0);
 request(c,0,true,10);assert(send(c,sm)==0&&get(c,main+16)==0x4f434653);
 assert(get(c,main+0x100)==0xdeadbeef);
 request(c,1,false,10,0x746573);assert(send(c,sm)==0);uint32_t set=get(c,main+12);
 request(c,0,false,8);assert(send(c,set)==0&&get(c,main+32,8)==0x53552d6e65ULL);
 request(c,0,false,100);auto old=c.memory;assert(send(c,set)!=0&&c.memory==old);
 request(c,0,false,8);old=c.memory;assert(send(c,0x1234)!=0&&c.memory==old);
 assert(c.setHeapSize(Core::heapGranule)==0&&c.heapBase+c.heapSize<=c.tlrBase);
 uint32_t h=0;assert(c.createThread(0x1000,0,c.tlrBase+4096,44,0,h)!=0);
 assert(c.createThread(0x1000,0,0x3000,44,0,h)==0&&c.startThread(h)==0);
 c.write(3,0x1234);assert(c.step(0xd51bd043));c.schedule(false);assert(c.currentThread==1);
 assert(c.step(0xd53bd061));auto worker=c.read(1);assert(worker==main+Core::tlrSize);
 assert(get(c,worker+0x100)==0&&c.step(0xd53bd042)&&c.read(2)==0);
 c.write(3,0x5678);assert(c.step(0xd51bd043));assert(c.store(worker+0x100,0xabcdef,4));
 request(c,0,false,8);assert(send(c,set)==0&&get(c,worker+32,8)==0x53552d6e65ULL);
 c.schedule(false);assert(c.currentThread==0&&c.step(0xd53bd042)&&c.read(2)==0x1234);
 assert(get(c,main+0x100)==0xdeadbeef);c.schedule(false);assert(c.step(0xd53bd042)&&c.read(2)==0x5678);
 c.schedule(true);assert(c.currentThread==0&&c.closeThread(h)==0&&get(c,worker+0x100)==0);
 assert(c.createThread(0x1000,0,0x3000,44,0,h)==0&&c.startThread(h)==0);c.schedule(false);
 assert(c.step(0xd53bd042)&&c.read(2)==0&&get(c,worker+32,8)==0);
 Core d;assert(d.mapStack());assert(d.mapRegion(d.memory.size()-Core::stackSize-Core::tlrPoolSize,4096,3));assert(!d.enableThreadLocal()&&!d.tlrBase);
}
