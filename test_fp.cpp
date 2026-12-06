#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <iostream>
#include <random>
int main(){
 Core c;std::mt19937 gen(55);const uint32_t ops[]={0x1e222820,0x1e223820,0x1e220820,0x1e221820};
 for(unsigned i=0;i<2000;++i){float a=int(gen()%2001)-1000,b=int(gen()%999)+1;double ad=a,bd=b;unsigned op=i%4;
  Core::putLane(c.simd[1],a);Core::putLane(c.simd[2],b);c.simd[0].fill(255);
  assert(c.step(ops[op]));float expected=op==0?a+b:op==1?a-b:op==2?a*b:a/b;assert(Core::lane<float>(c.simd[0])==expected);
  for(unsigned j=4;j<16;++j)assert(c.simd[0][j]==0);
  Core::putLane(c.simd[1],ad);Core::putLane(c.simd[2],bd);assert(c.step(ops[op]|(1u<<22)));
  double ed=op==0?ad+bd:op==1?ad-bd:op==2?ad*bd:ad/bd;assert(Core::lane<double>(c.simd[0])==ed);
 }
 for(unsigned j=0;j<16;j+=4){Core::putLane(c.simd[1],float(j+2),j);Core::putLane(c.simd[2],2.0f,j);}
 auto a=c.simd[1];assert(c.step(0x4e22d421));for(unsigned j=0;j<16;j+=4)assert(Core::lane<float>(c.simd[1],j)==Core::lane<float>(a,j)+2);
 assert(c.step(0x0ea2d420));for(unsigned j=0;j<8;j+=4)assert(Core::lane<float>(c.simd[0],j)==Core::lane<float>(a,j));for(unsigned j=8;j<16;++j)assert(c.simd[0][j]==0);
 assert(c.step(0x6e22dc20));assert(Core::lane<float>(c.simd[0],4)==16);assert(c.step(0x6e22fc20));assert(Core::lane<float>(c.simd[0],4)==4);
 Core::putLane(c.simd[1],3.0,0);Core::putLane(c.simd[1],7.0,8);Core::putLane(c.simd[2],2.0,0);Core::putLane(c.simd[2],4.0,8);
 assert(c.step(0x4e62d420));assert(Core::lane<double>(c.simd[0],0)==5&&Core::lane<double>(c.simd[0],8)==11);
 auto before=c.simd[0];assert(!c.step(0x0e62d420)&&c.simd[0]==before);
 c.write(1,0x80000000);assert(c.step(0x1e270020));assert(std::signbit(Core::lane<float>(c.simd[0])));assert(c.step(0x1e260002)&&c.read(2)==0x80000000);
 c.write(1,0xbff0000000000000ull);assert(c.step(0x9e670020));assert(c.step(0x9e660002)&&c.read(2)==c.read(1));
 assert(c.step(0x1e60c001)&&Core::lane<double>(c.simd[1])==1);assert(c.step(0x1e614020)&&Core::lane<double>(c.simd[0])==-1);
 assert(c.step(0x1e602008)&&c.nf&&!c.zf&&!c.cf&&!c.vf);assert(c.step(0x1e612000)&&c.nf);
 Core::putLane(c.simd[1],0.0f);Core::putLane(c.simd[2],0.0f);assert(c.step(0x1e222020)&&c.zf&&c.cf&&!c.nf&&!c.vf);
 c.fpsr=0;Core::putLane(c.simd[1],1.0f);assert(c.step(0x1e221820)&&std::isinf(Core::lane<float>(c.simd[0]))&&(c.fpsr&2));
 Core::putLane(c.simd[1],std::numeric_limits<float>::quiet_NaN());assert(c.step(0x1e222020)&&c.cf&&c.vf&&!c.nf&&!c.zf&&!(c.fpsr&1));assert(c.step(0x1e222030)&&(c.fpsr&1));
 assert(c.step(0xd53b4420)&&c.read(0)==c.fpsr);c.write(0,0);assert(c.step(0xd51b4420)&&c.fpsr==0);c.write(0,1);assert(!c.step(0xd51b4400));
 // Host rounding mode must not leak into the guest or be overwritten by it.
 std::fesetround(FE_DOWNWARD);std::feraiseexcept(FE_INVALID);Core::putLane(c.simd[1],1.0f);Core::putLane(c.simd[2],0x1.8p-24f);
 assert(c.step(0x1e222820)&&Core::lane<float>(c.simd[0])==0x1.000002p0f);assert(std::fegetround()==FE_DOWNWARD&&(std::fetestexcept(FE_INVALID)));std::fesetenv(FE_DFL_ENV);
 Core t;assert(t.mapRegion(0x1000,0x1000,5));assert(t.mapRegion(0x2000,0x1000,3));assert(t.mapStack());uint32_t h=0;assert(!t.createThread(0x1000,0,0x3000,44,0,h)&&!t.startThread(h));t.horizonTestMode=true;t.fpsr=3;t.write(0,0);assert(t.step(0xd4000161)&&t.currentThread==1&&t.fpsr==0);t.fpsr=16;t.write(0,0);assert(t.step(0xd4000161)&&t.currentThread==0&&t.fpsr==3);
 std::cout<<"4000 scalar FP cases; vector arithmetic, raw moves, compare, flags, rounding isolation and thread tests passed\n";
}
