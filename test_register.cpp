#include "app/src/main/cpp/core.hpp"
#include <cassert>
int main(){
 Core c;c.write(1,10);c.write(2,3);
 assert(c.step(0x8b020420)&&c.read(0)==16); // ADD X0,X1,X2,LSL #1
 assert(c.step(0xcb020020)&&c.read(0)==7);
 assert(c.step(0xaa020020)&&c.read(0)==11);
 assert(c.step(0xca020020)&&c.read(0)==9);
 assert(c.step(0x8a020020)&&c.read(0)==2);
 c.write(1,0xffffffff);c.write(2,1);
 assert(c.step(0x2b020020)&&c.read(0)==0&&c.zf&&c.cf);
 c.write(1,0x80000000);c.write(2,0);
 assert(c.step(0x2a810440)&&c.read(0)==0xc0000000); // ORR W0,W2,W1,ASR #1 (sign extended below)
 c.pc=0x1004;assert(c.step(0x10000040)&&c.read(0)==0x1008); // ADR +8
 assert(c.step(0xb0000000)&&c.read(0)==0x2000); // ADRP +4096
 c.write(1,10);c.write(2,3);c.zf=true;
 assert(c.step(0x9a820020)&&c.read(0)==10);
 c.zf=false;assert(c.step(0x9a820420)&&c.read(0)==4);
 assert(c.step(0xda820020)&&c.read(0)==~uint64_t(3));
 assert(c.step(0xda820420)&&c.read(0)==uint64_t(0)-3);
 assert(!c.step(0x0b028020)); // invalid 32-bit shift amount
 assert(!c.step(0x8bc20020)); // reserved arithmetic shift
}
