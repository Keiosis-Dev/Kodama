#include "app/src/main/cpp/core.hpp"
#include <cassert>
#include <random>
#include <iostream>
// Words checked with the Clang AArch64 assembler.
constexpr uint32_t ldpsw=0x697f0440, pre=0x69c10440, post=0x68c10440;
constexpr uint32_t ldnp64=0xa87f0440, stnp64=0xa83f0440, ldnp32=0x28410440, stnp32=0x28010440;
int main(){
 Core c; c.nf=c.cf=true;
 assert(c.mapRegion(0x1000,0x1000,3)); assert(c.mapRegion(0x2000,0x1000,1));
 assert(c.store(0x1000,0x80000000,4)&&c.store(0x1004,0x7fffffff,4));
 c.write(2,0x1008); assert(c.step(ldpsw)&&c.read(0)==0xffffffff80000000ULL&&c.read(1)==0x7fffffff&&c.read(2)==0x1008);
 c.write(2,0xff8);assert(c.step(pre)&&c.read(2)==0x1000&&c.read(0)==0xffffffff80000000ULL);
 assert(c.step(post)&&c.read(2)==0x1008&&c.read(1)==0x7fffffff);
 c.sp=0x1000;assert(c.step(0x69407fe0)&&c.read(0)==0xffffffff80000000ULL&&c.read(31)==0&&c.sp==0x1000);
 c.write(0,UINT64_MAX);c.write(1,0x123456789abcdef0ULL);c.write(2,0x1030);
 c.exclusiveAddress=0x1028;c.exclusiveSize=8;
 assert(c.step(stnp64)&&c.read(2)==0x1030&&!c.exclusiveSize);
 c.write(0,0);c.write(1,0);assert(c.step(ldnp64)&&c.read(0)==UINT64_MAX&&c.read(1)==0x123456789abcdef0ULL&&c.read(2)==0x1030);
 assert(c.step(stnp32));c.write(0,0);c.write(1,0);assert(c.step(ldnp32)&&c.read(0)==0xffffffff&&c.read(1)==0x9abcdef0&&c.read(2)==0x1030);
 assert(c.nf&&c.cf&&!c.zf&&!c.vf);
 // Non-writeback overlap is legal; pre/post overlap is rejected.
 c.write(2,0x1030);assert(c.step((ldnp64&~31u)|2u)&&c.read(2)==UINT64_MAX);
 c.write(2,0xff8);assert(!c.step((pre&~31u)|2u)&&c.read(2)==0xff8);
 assert(!c.step((ldpsw&~(31u<<10)))&&!c.step(ldpsw^(1u<<22))&&!c.step(ldpsw&~(3u<<23)));
 // Whole-pair validation prevents partial memory, destination, writeback, monitor changes.
 c.write(2,0x2008); c.write(0,7);c.write(1,8);c.exclusiveAddress=0x1ff8;c.exclusiveSize=8;
 assert(c.store(0x1ff8,42,8));c.exclusiveAddress=0x1ff8;c.exclusiveSize=8;
 assert(!c.step(stnp64));uint64_t v=0;assert(c.load(0x1ff8,v,8)&&v==42&&c.exclusiveSize==8&&c.read(2)==0x2008);
 c.write(2,0x2ffc);assert(!c.step(post)&&c.read(0)==7&&c.read(1)==8&&c.read(2)==0x2ffc);
 c.write(2,0);assert(!c.step(ldpsw)&&c.read(0)==7);assert(!c.step(ldnp64));
 // Compare optimized permission lookup against independent byte-by-byte map.
 Core p; std::array<unsigned,65536> perms{};std::mt19937 rng(84);
 for(unsigned i=0;i<256;i++){unsigned a=i*256,sz=1+rng()%256,mask=1+rng()%7;assert(p.mapRegion(a,sz,mask));for(unsigned j=a;j<a+sz;j++)perms[j]=mask;}
 for(unsigned i=0;i<50000;i++){uint64_t a=rng()%65540,len=rng()%40;unsigned mask=1+rng()%7;
  bool expected=len&&a<=perms.size()&&len<=perms.size()-a;
  if(expected)for(uint64_t j=a;j<a+len;j++)if((perms[j]&mask)!=mask){expected=false;break;}
  assert(p.canAccess(a,len,mask)==expected);
 }
 Core adjacent;assert(adjacent.mapRegion(0x1000,4,3)&&adjacent.mapRegion(0x1004,4,3));assert(adjacent.canAccess(0x1000,8,3));assert(!adjacent.canAccess(0x1000,9,3));assert(!adjacent.canAccess(UINT64_MAX,8,1));
 std::cout<<"PASS paired memory instructions, fault atomicity, 50,000 randomized permission comparisons\n";
}
