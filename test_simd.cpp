#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <random>
#include <iostream>
static uint32_t svc(unsigned id){return 0xd4000001u|(id<<5);}
int main(){
 Core c;std::mt19937 gen(54);
 const uint32_t ops[]={0x0e201c00,0x0e601c00,0x0ea01c00,0x0ee01c00,0x2e201c00};
 for(unsigned i=0;i<4000;++i){
  unsigned a=gen()%32,b=gen()%32,d=gen()%32,op=gen()%5,q=gen()%2;
  for(auto& v:c.simd)for(auto& x:v)x=uint8_t(gen());
  auto va=c.simd[a],vb=c.simd[b];Core::Vector expected{};
  for(unsigned j=0;j<(q?16u:8u);++j){unsigned x=va[j],y=vb[j];expected[j]=uint8_t(op==0?(x&y):op==1?(x&~y):op==2?(x|y):op==3?(x|~y):(x^y));}
  assert(c.step(ops[op]|(q<<30)|(b<<16)|(a<<5)|d)&&c.simd[d]==expected);
 }
 for(unsigned q=0;q<2;++q)for(unsigned i=0;i<256;++i){
  assert(c.step(0x0f00e400u|(q<<30)|((i>>5)<<16)|((i&31)<<5)|31));
  for(unsigned j=0;j<16;++j)assert(c.simd[31][j]==(j<(q?16u:8u)?i:0));
 }
 for(unsigned i=0;i<256;++i)c.memory[0x1000+i]=uint8_t(i);
 c.write(1,0x1000);assert(c.step(0x3dc00820));for(unsigned j=0;j<16;++j)assert(c.simd[0][j]==32+j);
 c.simd[2]=c.simd[0];c.sp=0x1100;assert(c.step(0x3d8007e2));for(unsigned j=0;j<16;++j)assert(c.memory[0x1110+j]==32+j);
 c.write(4,0x1000);assert(c.step(0xfd400483));for(unsigned j=0;j<16;++j)assert(c.simd[3][j]==(j<8?8+j:0));
 c.write(6,0x1200);c.simd[5].fill(0xab);assert(c.step(0xbd0004c5));for(unsigned j=0;j<4;++j)assert(c.memory[0x1204+j]==0xab);
 c.write(8,0x1020);assert(c.step(0x3cdf0107));assert(c.simd[7][0]==16&&c.read(8)==0x1020);
 c.write(10,0x1000);assert(c.step(0x3cc10549));assert(c.simd[9][15]==15&&c.read(10)==0x1010);
 c.write(12,0x1240);c.simd[11].fill(7);assert(c.step(0x3c9f0d8b));assert(c.memory[0x1230]==7&&c.read(12)==0x1230);
 c.write(14,0x1000);c.write(15,3);assert(c.step(0x3cef79cd));assert(c.simd[13][0]==48);
 c.write(2,0x1000);assert(c.step(0xad410440));assert(c.simd[0][0]==32&&c.simd[1][0]==48);
 c.sp=0x1300;c.simd[3].fill(3);c.simd[4].fill(4);assert(c.step(0x6dbf13e3));assert(c.sp==0x12f0&&c.memory[0x12f0]==3&&c.memory[0x12f8]==4);
 assert(c.step(0x2cc11be5));assert(c.sp==0x12f8&&c.simd[5][0]==3&&c.simd[6][0]==3&&c.simd[5][4]==0);
 c.pc=0x1004;assert(c.step(0x9c000007));assert(c.simd[7][15]==15);
 // Reject invalid or partial transfers without modifying destination/base/memory.
 Core p;assert(p.mapRegion(0x1000,0x1000,Core::Read|Core::Write));assert(p.mapRegion(0x2000,0x1000,Core::Read));
 p.simd[0].fill(0x55);p.simd[1].fill(0x66);p.write(2,0x1ff0);assert(!p.step(0xad000440));assert(p.memory[0x1ff0]==0);
 p.write(10,0x2ff8);auto old=p.simd[9];assert(!p.step(0x3cc10549)&&p.read(10)==0x2ff8&&p.simd[9]==old);
 p.write(1,0x1000);p.exclusiveAddress=0x1000;p.exclusiveSize=8;assert(p.step(0x3d800020)&&!p.exclusiveSize);
 assert(!p.step(0xfd800020)); // invalid Q encoding with nonzero size
 // Thread register isolation and restoration, including V31 (not a zero register).
 Core t;assert(t.mapRegion(0x1000,0x1000,5));assert(t.mapRegion(0x2000,0x1000,3));assert(t.mapStack());
 uint32_t h=0;assert(!t.createThread(0x1000,0,0x3000,44,0,h)&&!t.startThread(h));t.horizonTestMode=true;t.simd[31].fill(42);
 t.write(0,0);assert(t.step(svc(11))&&t.currentThread==1&&t.simd[31]==Core::Vector{});
 t.simd[31].fill(99);t.write(0,0);assert(t.step(svc(11))&&t.currentThread==0&&t.simd[31][15]==42);
 t.write(0,0);assert(t.step(svc(11))&&t.currentThread==1&&t.simd[31][15]==99);
 std::cout<<"SIMD: 4000 logical cases, 512 immediate cases, memory and thread tests passed\n";
}
