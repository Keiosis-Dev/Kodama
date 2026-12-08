#include "app/src/main/cpp/file_boot.hpp"
#include <cassert>
#include <random>
#include <iostream>
static void put(Core& c,uint64_t a,uint32_t w){for(unsigned i=0;i<4;i++)c.memory[a+i]=uint8_t(w>>(8*i));}
int main(){
 Core c;
 for(unsigned flags=0;flags<16;++flags){c.write(2,0xffffffff0fffffffULL|(uint64_t(flags)<<28));assert(c.step(0xd51b4202));assert(c.step(0xd53b4201));assert(c.read(1)==uint64_t(flags)<<28);}
 assert(c.step(0xd51b421f)&&c.step(0xd53b4201)&&c.read(1)==0);c.write(31,7);assert(c.step(0xd53b421f)&&c.read(31)==0);
 std::mt19937_64 rng(86);unsigned tests=0;
 for(unsigned q=0;q<2;++q)for(unsigned size=0;size<4;++size){
  if(!q&&size==3)continue;
  const unsigned width=1u<<size,bytes=q?16:8;
  for(unsigned sub=0;sub<2;++sub)for(unsigned t=0;t<3000;++t){
   for(auto& b:c.simd[1])b=uint8_t(rng());
   for(auto& b:c.simd[2])b=uint8_t(rng());
   if(t==0){c.simd[1].fill(255);c.simd[2].fill(1);}if(t==1){c.simd[1].fill(0);c.simd[2].fill(1);}
   auto a=c.simd[1],b=c.simd[2];Core::Vector expect{};
   // Independent byte-wise carry/borrow reference; reset at every lane.
   for(unsigned i=0;i<bytes;i+=width){int carry=0;for(unsigned j=i;j<i+width;++j){int v=int(a[j])+(sub?-int(b[j]):int(b[j]))+carry;expect[j]=uint8_t(v);carry=v<0?-1:v>255?1:0;}}
   unsigned d=t%3;uint32_t w=0x0e208400u|(q<<30)|(sub<<29)|(size<<22)|(2<<16)|(1<<5)|d;
   c.nf=true;c.zf=false;c.cf=true;c.vf=false;c.fpsr=17;
   assert(c.step(w)&&c.simd[d]==expect&&c.nf&&!c.zf&&c.cf&&!c.vf&&c.fpsr==17);++tests;
  }
 }
 auto v=c.simd[0];assert(!c.step(0x0ee28420)&&c.simd[0]==v);
 using R=Core::StopReason;
 c.pc=1;assert(!c.tick()&&c.lastStop.reason==R::MisalignedFetch&&c.lastStop.address==1&&!c.lastStop.hasInstruction);
 c.pc=65536;assert(!c.tick()&&c.lastStop.reason==R::FetchDenied&&!c.lastStop.hasInstruction);
 assert(c.mapRegion(0,4096,Core::Read|Core::Execute));c.pc=4096;assert(!c.tick()&&c.lastStop.reason==R::FetchDenied);
 c.pc=0;put(c,0,0xd4224680);assert(!c.tick()&&c.pc==0&&c.lastStop.reason==R::Breakpoint&&c.lastStop.instruction==0xd4224680&&c.lastStop.hasInstruction);
 assert(kodama::describeStop(c.lastStop).find("BRK #0x1234")!=std::string::npos);
 put(c,0,0xffffffff);assert(!c.tick()&&c.pc==0&&c.lastStop.reason==R::InstructionRejected);
 put(c,0,0xd4000001u|(0xffffu<<5));c.horizonTestMode=true;c.exclusiveAddress=128;c.exclusiveSize=8;
 assert(!c.tick()&&c.pc==0&&c.lastStop.reason==R::ServiceRejected&&c.exclusiveAddress==128&&c.exclusiveSize==8);
 c.write(0,100);put(c,0,0xd4000001u|(11u<<5));assert(!c.tick()&&c.exclusiveSize==8);
 put(c,0,0xd4000001u|(7u<<5));assert(c.tick()&&c.halted&&c.exclusiveSize==0&&c.lastStop.reason==R::None);
 assert(!c.tick()&&c.lastStop.reason==R::Halted);c.halted=false;c.stalled=true;assert(!c.tick()&&c.lastStop.reason==R::Stalled);
 c.stalled=false;c.pc=4;put(c,4,0xd503201f);assert(c.tick()&&c.pc==8&&c.lastStop.reason==R::None);
 auto f=kodama::diagnosticNro();for(unsigned i=0;i<4;++i)f[0x80+i]=uint8_t(0xd4224680u>>(8*i));
 auto boot=kodama::runDiagnosticNro(f);assert(boot.state==kodama::BootResult::Fault&&boot.pc==0x1080&&boot.detail.find("BRK #0x1234")!=std::string::npos);
 std::cout<<tests<<" SIMD cases plus flags and stop checks passed\n";
}
