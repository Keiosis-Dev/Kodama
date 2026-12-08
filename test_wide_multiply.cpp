#include "app/src/main/cpp/nro_loader.hpp"
#include <cassert>
#include <random>
#include <iostream>
static constexpr uint32_t smaddl=0x9b220c20,smsubl=0x9b228c20,umaddl=0x9ba20c20,umsubl=0x9ba28c20,smulh=0x9b427c20,umulh=0x9bc27c20;
static __int128 signedBits(uint64_t v,unsigned bits){
 const __int128 top=__int128(1)<<(bits-1),range=top*2;
 return __int128(v)>=top?__int128(v)-range:__int128(v);
}
int main(){
 Core c; c.nf=c.cf=true;c.zf=c.vf=false;
 auto check=[&](uint64_t a,uint64_t b,uint64_t acc){
  c.write(1,a);c.write(2,b);c.write(3,acc);
  const uint64_t up=uint64_t(uint32_t(a))*uint32_t(b);
  const uint64_t sp=uint64_t(signedBits(uint32_t(a),32)*signedBits(uint32_t(b),32));
  assert(c.step(smaddl)&&c.read(0)==acc+sp);
  assert(c.step(smsubl)&&c.read(0)==acc-sp);
  assert(c.step(umaddl)&&c.read(0)==acc+up);
  assert(c.step(umsubl)&&c.read(0)==acc-up);
  assert(c.step(umulh)&&c.read(0)==uint64_t((__uint128_t(a)*b)>>64));
  const auto signedProduct=signedBits(a,64)*signedBits(b,64);
  assert(c.step(smulh)&&c.read(0)==uint64_t(__uint128_t(signedProduct)>>64));
  assert(c.nf&&c.cf&&!c.zf&&!c.vf);
 };
 constexpr uint64_t values[]={0,1,2,0x7fffffff,0x80000000,0xffffffff,0x100000000ULL,0x7fffffffffffffffULL,0x8000000000000000ULL,UINT64_MAX};
 for(auto a:values)for(auto b:values)check(a,b,UINT64_MAX);
 std::mt19937_64 rng(0x4b4f44414d41ULL);
 for(unsigned i=0;i<20000;i++){auto a=rng(),b=rng(),acc=rng();check(a,b,acc);}
 // Independently assembled aliases, overlapping register and zero-register operands.
 c.write(1,UINT64_MAX);c.write(2,2);
 assert(c.step(0x9b227c24)&&c.read(4)==UINT64_MAX-1);
 assert(c.step(0x9ba27c24)&&c.read(4)==0x1fffffffeULL);
 assert(c.step(0x9b22fc24)&&c.read(4)==2);
 assert(c.step(0x9ba2fc24)&&c.read(4)==uint64_t(0)-0x1fffffffeULL);
 assert(c.step(0x9b427c21)&&c.read(1)==UINT64_MAX);
 assert(c.step((umulh&~31u)|31u)&&c.read(31)==0);
 assert(c.step((smaddl&~(31u<<5))|(31u<<5))&&c.read(0)==c.read(3));
 const auto old=c.read(0);assert(!c.step(smulh^(1u<<10))&&c.read(0)==old); // reserved accumulator
 assert(!c.step(smaddl^(1u<<31))&&c.read(0)==old); // invalid 32-bit form
 // Exercise fetched instructions in a synthetic NRO, including ExitProcess.
 std::vector<uint8_t> f(0xa0);auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;i++)f[p+i]=v>>(8*i);};
 put(0,0x14000020);put(0x10,0x304f524e);put(0x18,0xa0);put(0x24,0xa0);put(0x28,0xa0);put(0x30,0xa0);
 put(0x80,0xd2800121);put(0x84,0xd28000e2);put(0x88,0xd2800043);put(0x8c,smaddl);put(0x90,0xd40000e1);
 std::string error;assert(loadNro(f,c,error));for(int i=0;i<6;i++)assert(c.tick());assert(c.halted&&c.read(0)==65);
 std::cout<<"PASS 20,100 operand triples (120,600 multiply checks), flags, aliases, reserved encodings, NRO execution\n";
}
