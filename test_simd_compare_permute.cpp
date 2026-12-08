#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <random>
#include <iostream>
int main(){
 Core c;std::mt19937_64 rng(87);unsigned checks=0;
 const uint32_t cmp[]={0x2e208c00,0x0e208c00,0x0e203400,0x0e203c00,0x2e203400,0x2e203c00};
 const uint32_t perm[]={0x0e003800,0x0e007800,0x0e001800,0x0e005800,0x0e002800,0x0e006800};
 for(unsigned q=0;q<2;++q)for(unsigned size=0;size<4;++size){
  if(!q&&size==3)continue;
  unsigned width=1u<<size,bytes=q?16:8,count=bytes/width;
  for(unsigned t=0;t<600;++t){
   Core::Vector a{},b{};for(auto& x:a)x=uint8_t(rng());for(auto& x:b)x=uint8_t(rng());
   if(t%7==0)b=a;
   if(t%7==1){a.fill(0xff);b.fill(0);}
   if(t%7==2){a.fill(0);b.fill(0xff);}
   if(t%7==3){a.fill(0);b.fill(0);for(unsigned i=width-1;i<bytes;i+=width)a[i]=0x80;}
   unsigned d=t%3;uint32_t fields=(q<<30)|(size<<22)|(2<<16)|(1<<5)|d;
   for(unsigned op=0;op<6;++op){
    Core::Vector expected{};
    for(unsigned i=0;i<bytes;i+=width){
     int order=0;bool overlap=false;
     for(unsigned j=0;j<width;++j){if(a[i+j]!=b[i+j])order=a[i+j]>b[i+j]?1:-1;overlap|=(a[i+j]&b[i+j])!=0;}
     int signedOrder=order;if((a[i+width-1]^b[i+width-1])&0x80)signedOrder=-order;
     bool yes=op==0?order==0:op==1?overlap:op==2?signedOrder>0:op==3?signedOrder>=0:op==4?order>0:order>=0;
     std::fill_n(expected.begin()+i,width,yes?255:0);
    }
    c.simd[1]=a;c.simd[2]=b;c.nf=true;c.zf=false;c.cf=true;c.vf=false;c.fpsr=17;
    assert(c.step(cmp[op]|fields)&&c.simd[d]==expected&&c.nf&&!c.zf&&c.cf&&!c.vf&&c.fpsr==17);++checks;
   }
   for(unsigned op=0;op<6;++op){
    Core::Vector expected{};unsigned pos=0;
    auto append=[&](const Core::Vector& v,unsigned lane){std::copy_n(v.begin()+lane*width,width,expected.begin()+pos);pos+=width;};
    if(op<2){for(unsigned i=(op%2)*count/2;i<(op%2+1)*count/2;++i){append(a,i);append(b,i);}}
    else if(op<4){for(const auto& v:{a,b})for(unsigned i=op%2;i<count;i+=2)append(v,i);}
    else{for(unsigned i=op%2;i<count;i+=2){append(a,i);append(b,i);}}
    c.simd[1]=a;c.simd[2]=b;assert(c.step(perm[op]|fields)&&c.simd[d]==expected&&c.nf&&!c.zf&&c.cf&&!c.vf&&c.fpsr==17);++checks;
   }
  }
 }
 for(unsigned q=0;q<2;++q){unsigned bytes=q?16:8;for(unsigned imm=0;imm<16;++imm)for(unsigned d=0;d<3;++d){
  Core::Vector a{},b{},expected{};for(unsigned i=0;i<16;++i){a[i]=uint8_t(i);b[i]=uint8_t(i+32);}c.simd[1]=a;c.simd[2]=b;auto old=c.simd[d];
  bool ok=c.step(0x2e000000u|(q<<30)|(2<<16)|(imm<<11)|(1<<5)|d);
  if(imm>=bytes){assert(!ok&&c.simd[d]==old);}else{for(unsigned i=0;i<bytes;++i)expected[i]=i+imm<bytes?uint8_t(i+imm):uint8_t(i+imm-bytes+32);assert(ok&&c.simd[d]==expected);}++checks;
 }}
 // Reserved 1D vector arrangements, including destination aliases.
 for(auto op:cmp){auto old=c.simd[1];assert(!c.step(op|(3u<<22)|(2<<16)|(1<<5)|1)&&c.simd[1]==old);++checks;}
 for(auto op:perm){auto old=c.simd[2];assert(!c.step(op|(3u<<22)|(2<<16)|(1<<5)|2)&&c.simd[2]==old);++checks;}
 std::cout<<checks<<" SIMD comparison, permutation, and reserved encoding checks passed\n";
}
