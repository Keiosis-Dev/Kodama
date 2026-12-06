#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <random>
int main(){
 Core c;assert(c.mapRegion(0x1000,0x1000,Core::Read|Core::Write));
 assert(c.mapRegion(0x2000,0x1000,Core::Read));assert(c.mapRegion(0x3000,0x1000,Core::Read|Core::Execute));assert(c.mapStack());
 std::mt19937_64 rng(53);
 for(unsigned width=0;width<4;width++)for(unsigned i=0;i<1000;i++){
  unsigned size=1u<<width;uint32_t enc=width<<30;uint64_t a=0x1000+8*(i%500),old=rng(),next=rng(),v=0;
  uint64_t mask=size==8?UINT64_MAX:(1ULL<<(8*size))-1;
  c.write(1,a);assert(c.store(a,old,size));
  assert(c.step(enc|0x085f7c20u|(i%2?0x8000:0)));assert(c.read(0)==(old&mask));
  c.write(0,next);assert(c.step(enc|0x08027c20u|(i%2?0x8000:0)));assert(c.read(2)==0);assert(c.load(a,v,size)&&v==(next&mask));
  c.write(0,old);assert(c.step(enc|0x08027c20u));assert(c.read(2)==1);assert(c.load(a,v,size)&&v==(next&mask));
  assert(c.step(enc|0x08dffc20u)&&c.read(0)==(next&mask));c.write(0,old);assert(c.step(enc|0x089ffc20u));assert(c.load(a,v,size)&&v==(old&mask));
 }
 c.write(1,0x1000);assert(c.step(0xc85f7c20));assert(c.store(0x1004,0,1));assert(c.step(0xc8027c20)&&c.read(2)==1);
 assert(c.step(0xc85f7c20));assert(c.store(0x1010,0,8));assert(c.step(0xc8027c20)&&c.read(2)==0);
 assert(c.step(0xc85f7c20));assert(c.step(0xd5033f5f));assert(c.step(0xc8027c20)&&c.read(2)==1);
 assert(c.step(0xc85f7c20));assert(c.step(0xd503305f));assert(c.step(0xc8027c20)&&c.read(2)==1);
 assert(c.step(0xc85f7c20));c.write(1,0x1010);assert(c.step(0xc8027c20)&&c.read(2)==1);
 c.write(1,0x1000);assert(c.step(0xc85f7c20));assert(c.step(0x88027c20)&&c.read(2)==1);
 assert(c.step(0xc85f7c20));c.schedule(false);assert(c.step(0xc8027c20)&&c.read(2)==1);
 c.write(1,0x1001);assert(!c.step(0xc85f7c20));assert(!c.step(0xc8027c20));assert(!c.step(0xc8dffc20));
 c.write(1,0x2000);assert(c.step(0xc85f7c20));assert(!c.step(0xc8027c20));assert(!c.step(0xc89ffc20));
 c.write(1,0x4000);assert(!c.step(0xc85f7c20));assert(!c.step(0xc8dffc20));
 c.write(1,0x1000);assert(!c.step(0xc8007c20));assert(!c.step(0xc8017c20));assert(!c.step(0xc87f0820));
 c.sp=0x1000;assert(c.step(0xc8dfffe0));assert(c.step(0xd5033bbf));assert(c.step(0xd5033f9f));assert(c.step(0xd5033fdf));assert(!c.step(0xd50330bf));
 // A retry loop: ldxr; add; stxr; cbnz; nop.
 uint32_t program[]={0xc85f7c20,0x91000400,0xc8027c20,0x35ffffa2,0xd503201f};
 for(unsigned i=0;i<5;i++)for(unsigned j=0;j<4;j++)c.memory[0x3000+i*4+j]=uint8_t(program[i]>>(8*j));
 // Switch away with a reservation, then back. No reservation may survive.
 Core t;assert(t.mapRegion(0x1000,0x1000,5));assert(t.mapRegion(0x2000,0x2000,3));assert(t.mapStack());t.horizonTestMode=true;
 uint32_t h=0;assert(t.createThread(0x1000,0,0x3000,44,0,h)==0);assert(t.startThread(h)==0);
 t.write(1,0x3000);assert(t.store(0x3000,55,8));assert(t.step(0xc85f7c20));t.schedule(false);assert(t.currentThread==1);
 t.write(1,0x3000);t.write(0,99);assert(t.step(0xc8027c20)&&t.read(2)==1);assert(t.store(0x3000,77,8));t.schedule(false);assert(t.currentThread==0);
 assert(t.step(0xc8027c20)&&t.read(2)==1);uint64_t saved=0;assert(t.load(0x3000,saved,8)&&saved==77);
 c.pc=0x3000;c.write(1,0x1000);assert(c.store(0x1000,41,8));for(int i=0;i<5;i++)assert(c.tick());uint64_t v=0;assert(c.load(0x1000,v,8)&&v==42&&c.pc==0x3014);
}
