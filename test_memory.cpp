#include "app/src/main/cpp/elf_loader.hpp"
#include <cassert>
int main(){
 Core c(2*1024*1024);assert(c.sp==c.memory.size());
 assert(c.mapRegion(0x10000,4,Core::Read|Core::Execute));
 assert(c.mapRegion(0x10004,4,Core::Read));
 assert(c.mapRegion(0x20000,8,Core::Read|Core::Write));
 assert(c.mapRegion(0x20008,8,Core::Read));
 assert(c.mapStack());
 assert(!c.mapRegion(0x10002,4,Core::Write));assert(!c.mapRegion(UINT64_MAX,8,Core::Read));assert(!c.mapRegion(0,0,Core::Read));
 uint64_t v=99;assert(c.load(0x10000,v,8)&&v==0);assert(!c.store(0x10000,42,4));assert(!c.load(0x30000,v,4));
 assert(c.store(0x20000,123,8));assert(!c.store(0x20004,0,8));assert(c.load(0x20000,v,8)&&v==123);
 c.pc=0x20000;assert(!c.tick()&&c.pc==0x20000);
 c.memory[0x10000]=0x1f;c.memory[0x10001]=0x20;c.memory[0x10002]=3;c.memory[0x10003]=0xd5;c.pc=0x10000;assert(c.tick()&&c.pc==0x10004);assert(!c.tick());
 c.write(0,44);c.write(1,55);c.write(2,0x20000);assert(!c.step(0xa9000440));assert(c.load(0x20000,v,8)&&v==123); // STP must not partially write
 assert(c.store(c.sp-8,22,8));assert(!c.store(c.sp,22,8));
 bool rejected=false;try{Core bad(Core::maxMemory+4096);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
 // Load a static ELF above the old 64 KiB limit and verify permissions.
 std::vector<uint8_t> f(124);auto put=[&](size_t p,uint64_t x,unsigned n){for(unsigned i=0;i<n;i++)f[p+i]=x>>(8*i);};
 put(0,0x464c457f,4);f[4]=2;f[5]=1;f[6]=1;put(16,2,2);put(18,183,2);put(20,1,4);put(24,0x100000,8);put(32,64,8);put(52,64,2);put(54,56,2);put(56,1,2);put(64,1,4);put(68,5,4);put(72,120,8);put(80,0x100000,8);put(96,4,8);put(104,4,8);put(120,0xd2800540,4);
 std::string e;assert(loadElf(f,c,e));assert(c.memory.size()==2*1024*1024&&c.pc==0x100000);assert(c.tick()&&c.read(0)==42);assert(!c.store(0x100000,0,4));assert(!c.tick());
 Core small;assert(!loadElf(f,small,e));assert(small.pc==0&&!small.mapped);
}
