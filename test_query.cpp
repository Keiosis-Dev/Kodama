#include "app/src/main/cpp/core.hpp"
#include <cassert>
int main(){
 Core c(8*Core::heapGranule);c.horizonTestMode=true;
 assert(c.mapRegion(0x1000,0x1000,Core::Read|Core::Execute));
 assert(c.mapRegion(0x2000,0x1000,Core::Read|Core::Write));assert(c.mapStack());
 uint64_t output=0x2000;
 auto query=[&](uint64_t addr,uint64_t out){c.write(0,out);c.write(2,addr);c.write(1,123);assert(c.step(0xd40000c1));return c.read(0);};
 auto field=[&](unsigned offset,unsigned size){uint64_t v;assert(c.load(output+offset,v,size));return v;};
 assert(query(0x1100,output)==0&&c.read(1)==0);assert(field(0,8)==0x1000&&field(8,8)==0x1000&&field(16,4)==3&&field(24,4)==5);
 assert(query(0x3001,output)==0);assert(field(0,8)==0x3000&&field(16,4)==0&&field(24,4)==0);
 assert(c.setHeapSize(Core::heapGranule)==0);assert(query(c.heapBase,output)==0);assert(field(0,8)==c.heapBase&&field(8,8)==Core::heapGranule&&field(16,4)==5&&field(24,4)==3);
 assert(query(c.sp-8,output)==0&&field(16,4)==11);
 assert(query(c.memory.size(),output)!=0&&field(16,4)==11);assert(query(0x1000,0x1000)!=0);assert(query(0x1000,0x2ff0)!=0);
 assert(c.mapRegion(0x4000,8,Core::Read));assert(query(0x4000,output)!=0&&field(16,4)==11);
 Core flat;assert(!flat.step(0xd40000c1));flat.horizonTestMode=true;assert(flat.step(0xd40000c1)&&flat.read(0)!=0);
}
