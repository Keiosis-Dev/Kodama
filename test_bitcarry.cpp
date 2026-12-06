#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <random>
int main(){
 Core c; c.write(1,0x0123456789abcdefULL);c.nf=c.cf=c.vf=true;c.zf=false;
 assert(c.step(0xdac00020)&&c.read(0)==0xf7b3d591e6a2c480ULL);
 assert(c.step(0xdac00420)&&c.read(0)==0x23016745ab89efcdULL);
 assert(c.step(0xdac00820)&&c.read(0)==0x67452301efcdab89ULL);
 assert(c.step(0xdac00c20)&&c.read(0)==0xefcdab8967452301ULL);
 assert(c.step(0x5ac00820)&&c.read(0)==0xefcdab89U);
 assert(c.step(0x5ac00020)&&c.read(0)==0xf7b3d591U);
 assert(c.step(0x5ac00420)&&c.read(0)==0xab89efcdU);
 assert(c.step(0xdac01020)&&c.read(0)==7);
 assert(c.step(0xdac01420)&&c.read(0)==6);
 assert(c.nf&&c.cf&&c.vf&&!c.zf);
 c.write(1,UINT64_MAX);assert(c.step(0xdac01420)&&c.read(0)==63);assert(c.step(0x5ac01420)&&c.read(0)==31);
 c.write(1,0);assert(c.step(0xdac01020)&&c.read(0)==64);assert(c.step(0x5ac01020)&&c.read(0)==32);
 assert(c.step(0x5ac01420)&&c.read(0)==31);
 auto before=c.read(0);assert(!c.step(0x5ac00c20)&&c.read(0)==before);assert(!c.step(0xdac01820)&&c.read(0)==before);
 std::mt19937_64 rng(46);
 for(unsigned bits:{32u,64u})for(bool sub:{false,true})for(bool flags:{false,true})for(unsigned carry:{0u,1u})for(unsigned i=0;i<2000;i++){
  uint64_t mask=bits==64?UINT64_MAX:UINT32_MAX,sign=1ULL<<(bits-1);
  uint64_t cases[]={0,1,mask,mask-1,sign,sign-1,sign+1};
  uint64_t a=i<49?cases[i/7]:rng()&mask,b=i<49?cases[i%7]:rng()&mask;
  c.write(1,a);c.write(2,b);c.cf=carry;c.nf=true;c.zf=false;c.vf=true;
  uint32_t w=0x1a020020u|(bits==64?0x80000000u:0)|(sub?0x40000000u:0)|(flags?0x20000000u:0);
  using U=unsigned __int128;using S=__int128;
  U sum=U(a)+U(sub?(~b)&mask:b)+carry;uint64_t expected=uint64_t(sum)&mask;
  auto signedval=[&](uint64_t v)->S{return (v&sign)?S(v)-(S(1)<<bits):S(v);};
  S signedSum=sub?signedval(a)-signedval(b)-S(1-carry):signedval(a)+signedval(b)+carry;
  assert(c.step(w)&&c.read(0)==expected);
  if(flags){assert(c.cf==bool(sum>>bits));assert(c.nf==bool(expected&sign));assert(c.zf==(expected==0));assert(c.vf==(signedSum< -S(sign)||signedSum>S(sign)-1));}
  else assert(c.cf==bool(carry)&&c.nf&&!c.zf&&c.vf);
 }
}
