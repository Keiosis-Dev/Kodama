#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <random>
int main(){
 Core c;c.sp=0x1000;c.write(2,0xfffffffe);assert(c.step(0x8b22cfe0)&&c.read(0)==0xff0);
 c.write(2,2);assert(c.step(0xcb2273ff)&&c.sp==0xfe0);
 c.write(1,7);c.write(2,0xff);assert(c.step(0x2b228820)&&c.read(0)==3&&c.cf&&!c.nf&&!c.zf&&!c.vf);
 c.write(2,c.sp);assert(c.step(0xeb2263ff)&&c.zf&&c.cf&&c.sp==0xfe0);
 c.write(1,3);c.write(2,4);assert(c.step(0xfa420025)&&c.nf&&!c.zf&&!c.cf&&!c.vf);
 assert(c.step(0x3a47182a)&&!c.nf&&!c.zf&&!c.cf&&!c.vf);
 c.zf=false;assert(c.step(0xfa420025)&&!c.nf&&c.zf&&!c.cf&&c.vf);
 c.write(1,0x123456789abcdef0ULL);c.write(2,0xfedcba9876543210ULL);
 assert(c.step(0x93c23420)&&c.read(0)==((0xfedcba9876543210ULL>>13)|(0x123456789abcdef0ULL<<51)));
 assert(c.step(0x13827c20)&&c.read(0)==((uint32_t(0x76543210)>>31)|(uint32_t(0x9abcdef0)<<1)));
 auto old=c.read(0);assert(!c.step(0x8b22d7e0)&&c.read(0)==old); // shift 5 invalid
 assert(!c.step(0x13828020)&&c.read(0)==old); // 32-bit EXTR shift 32
 std::mt19937_64 rng(48);
 for(unsigned bits:{32u,64u})for(unsigned opt=0;opt<8;opt++)for(unsigned shift=0;shift<=4;shift++)for(bool sub:{false,true})for(unsigned i=0;i<100;i++){
  using U=unsigned __int128;using S=__int128;
  uint64_t mask=bits==64?UINT64_MAX:UINT32_MAX,sign=1ULL<<(bits-1);
  uint64_t a=rng()&mask,b=rng();unsigned len=std::min(bits,8u<<(opt&3));
  U modulus=U(1)<<len;S extended=S(U(b)%modulus);
  if((opt&4)&&extended>=S(modulus/2))extended-=S(modulus);
  uint64_t rhs=uint64_t(extended*S(1u<<shift))&mask;
  U sum=U(a)+U(sub?(~rhs)&mask:rhs)+(sub?1:0);uint64_t want=uint64_t(sum)&mask;
  auto sv=[&](uint64_t x){return x&sign?S(x)-(S(1)<<bits):S(x);};
  S exact=sub?sv(a)-sv(rhs):sv(a)+sv(rhs);
  c.write(1,a);c.write(2,b);uint32_t op=0x2b220020u|(bits==64?0x80000000u:0)|(sub?0x40000000u:0)|(opt<<13)|(shift<<10);
  assert(c.step(op)&&c.read(0)==want&&c.nf==bool(want&sign)&&c.zf==(want==0)&&c.cf==bool(sum>>bits)&&c.vf==(exact< -S(sign)||exact>S(sign)-1));
 }
 for(unsigned bits:{32u,64u})for(unsigned shift=0;shift<bits;shift++)for(unsigned i=0;i<50;i++){
  uint64_t mask=bits==64?UINT64_MAX:UINT32_MAX,a=rng()&mask,b=rng()&mask;
  unsigned __int128 pair=(static_cast<unsigned __int128>(a)<<bits)|b;
  c.write(1,a);c.write(2,b);assert(c.step(0x13820020u|(bits==64?0x80400000u:0)|(shift<<10))&&c.read(0)==(uint64_t(pair>>shift)&mask));
 }
}
