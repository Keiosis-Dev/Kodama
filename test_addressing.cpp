#include "app/src/main/cpp/core.hpp"
#include <cassert>
int main(){
 Core c;c.write(1,0x1008);assert(c.store(0x1000,0x123456789abcdef0ULL,8));
 assert(c.step(0xf85f8020)&&c.read(0)==0x123456789abcdef0ULL); // LDUR
 c.write(2,0x12345678);c.write(3,0x1014);assert(c.step(0xb81fc062));uint64_t v;assert(c.load(0x1010,v,4)&&v==0x12345678);
 c.write(5,0x1000);assert(c.step(0xf84084a4)&&c.read(4)==c.read(0)&&c.read(5)==0x1008);
 c.write(6,42);c.write(7,0x1020);assert(c.step(0xf81f8ce6)&&c.read(7)==0x1018&&c.load(0x1018,v,8)&&v==42);
 c.write(9,0x2000);assert(c.store(0x2001,0x80,1)&&c.store(0x2002,0x8001,2)&&c.store(0x2004,0x80000002,4));
 assert(c.step(0x39800528)&&c.read(8)==0xffffffffffffff80ULL);
 assert(c.step(0x39c00528)&&c.read(8)==0xffffff80);
 assert(c.step(0x79800528)&&c.read(8)==0xffffffffffff8001ULL);
 assert(c.step(0xb9800528)&&c.read(8)==0xffffffff80000002ULL);
 c.write(11,0x1000);c.write(12,3);assert(c.step(0xf86c796a)&&c.read(10)==42);
 c.write(12,0x100000004ULL);assert(c.step(0xb86c596a)&&c.read(10)==0x12345678);
 c.write(11,0x1008);c.write(12,0xffffffff);assert(c.step(0xf86cd96a)&&c.read(10)==c.read(0));
 c.pc=0x3004;assert(c.store(0x300c,0x87654321,8));assert(c.step(0x58000060)&&c.read(0)==0x87654321);
 c.pc=0x3008;assert(c.step(0x18000041)&&c.read(1)==0x87654321);
 c.pc=0x300c;assert(c.step(0x98000022)&&c.read(2)==0xffffffff87654321ULL);
 // Faults must not modify either the destination or writeback register.
 c.write(5,65536);c.write(4,99);assert(!c.step(0xf84084a4)&&c.read(5)==65536&&c.read(4)==99);
 c.write(7,0);assert(!c.step(0xf81f8ce6)&&c.read(7)==0);
 assert(!c.step(0xf84084a5)); // overlapping writeback
 assert(!c.step(0xf9800020)); // PRFM not emulated
 Core protectedCore;assert(protectedCore.mapRegion(0x1000,8,Core::Read));protectedCore.write(7,0x1008);assert(!protectedCore.step(0xf81f8ce6)&&protectedCore.read(7)==0x1008);
 // Bitfield aliases, including negative sign-extension and destination merge.
 c.write(1,0x80000001);assert(c.step(0x93407c20)&&c.read(0)==0xffffffff80000001ULL);
 c.write(3,0x123abc00);assert(c.step(0xd3484c62)&&c.read(2)==0xabc);
 c.write(5,0x80);assert(c.step(0x93781ca4)&&c.read(4)==0xffffffffffff8000ULL);
 c.write(6,0x12345678);c.write(7,0xab);assert(c.step(0x33181ce6)&&c.read(6)==0x1234ab78);
 c.write(9,0xf0000001);assert(c.step(0x531c6d28)&&c.read(8)==16);
 c.write(11,1ULL<<63);assert(c.step(0x937ffd6a)&&c.read(10)==UINT64_MAX);
 assert(!c.step(0x13407c20)); // invalid 32-bit N field
}
