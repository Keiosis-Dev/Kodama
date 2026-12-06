#include "app/src/main/cpp/core.hpp"
#include <cassert>
static uint32_t svc(unsigned id){return 0xd4000001u|(id<<5);}
static uint64_t get(Core& c,uint64_t addr,unsigned size=4){uint64_t v=0;assert(c.load(addr,v,size));return v;}
static void request(Core& c,uint32_t cmd,bool pid,unsigned words,uint64_t payload=0){
 std::fill(c.memory.begin()+0x3000,c.memory.begin()+0x4000,0);
 assert(c.store(0x3000,4,4));assert(c.store(0x3004,words|(pid?0x80000000u:0),4));
 if(pid)assert(c.store(0x3008,1,4));
 uint64_t p=pid?0x3020:0x3010;
 assert(c.store(p,0x49434653,4)&&c.store(p+8,cmd,4)&&c.store(p+16,payload,8));
}
static uint64_t send(Core& c,uint32_t h,uint64_t addr=0x3000,uint64_t size=4096){
 c.write(0,addr);c.write(1,size);c.write(2,h);assert(c.step(svc(0x22)));return c.read(0);
}
int main(){
 Core c;c.horizonTestMode=true;assert(c.mapRegion(0x1000,4096,5));assert(c.mapRegion(0x2000,8192,3));assert(c.mapRegion(0x4000,4096,1));assert(c.mapStack());
 // Connect using the actual instruction fetch path.
 auto w=svc(0x1f);for(unsigned i=0;i<4;++i)c.memory[0x1000+i]=uint8_t(w>>(i*8));
 assert(c.store(0x2000,0x003a6d73,4));c.pc=0x1000;c.write(1,0x2000);assert(c.tick()&&c.read(0)==0);uint32_t sm=c.read(1);
 request(c,1,false,10,0x746573);assert(send(c,sm)!=0);assert(get(c,0x3010)==0x49434653);
 request(c,0,true,10);assert(send(c,sm)==0);assert(get(c,0x3010)==0x4f434653);
 request(c,1,false,10,0x746573);assert(send(c,sm)==0);assert(get(c,0x3004)==0x80000008&&get(c,0x3008)==32);uint32_t set=get(c,0x300c);assert(set!=sm);
 request(c,0,false,8);assert(send(c,set)==0);assert(get(c,0x3010)==0x4f434653&&get(c,0x3020,8)==0x53552d6e65ULL);
 request(c,99,false,8);auto before=c.memory;assert(send(c,set)!=0&&c.memory==before);
 request(c,0,false,1);before=c.memory;assert(send(c,set)!=0&&c.memory==before);
 request(c,0,false,8);assert(c.store(0x3000,0x10004,4));before=c.memory;assert(send(c,set)!=0&&c.memory==before);
 assert(send(c,set,0x3001)==0xcc01&&send(c,set,0x3000,128)==0xca01&&send(c,set,0x4000)==0xe601);
 c.write(0,set);assert(c.step(svc(0x16))&&c.read(0)==0);assert(send(c,set)==0xe401);
 // Sessions and threads use disjoint handles; exhaustion and stale IDs fail.
 for(int i=0;i<15;i++){uint32_t h=0;assert(c.connectPort(0x2000,h)==0&&h!=set);}
 uint32_t h=0;assert(c.connectPort(0x2000,h)!=0);assert(c.closeHandle(sm)==0);assert(c.connectPort(0x2000,h)==0&&h!=sm);
 assert(c.connectPort(0x4fff,h)!=0);assert(c.store(0x2000,0x1234,4));assert(c.connectPort(0x2000,h)!=0);
}
