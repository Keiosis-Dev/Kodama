#include "app/src/main/cpp/core.hpp"
#include <cassert>
int main(){
 Core c;c.write(0,0xffffffff);assert(c.step(0x31000401)); // ADDS W1,W0,#1
 assert(c.read(1)==0&&c.zf&&c.cf&&!c.nf&&!c.vf);
 c.write(0,0x7fffffff);assert(c.step(0x31000401));assert(c.nf&&c.vf&&!c.cf&&!c.zf);
 c.write(0,0x80000000);assert(c.step(0x71000401));assert(c.vf&&c.cf&&!c.nf);
 c.write(0,0);assert(c.step(0xf100041f));assert(c.nf&&!c.cf&&!c.zf&&c.sp==65536);
 c.write(0,1);assert(c.step(0xf100041f));assert(c.zf&&c.cf);
 c.pc=4;assert(c.step(0x54000040)&&c.pc==8); // B.EQ +8
 c.pc=4;assert(c.step(0x54000041)&&c.pc==4);
 c.write(0,0);c.pc=4;assert(c.step(0x36000040)&&c.pc==8);
 c.write(0,1);c.pc=4;assert(c.step(0x37000040)&&c.pc==8);
 c.write(0,0x123456789abcdef0ULL);c.write(1,256);
 assert(c.step(0x39000020));assert(c.step(0x39400022)&&c.read(2)==0xf0);
 assert(c.step(0x79000420));assert(c.step(0x79400422)&&c.read(2)==0xdef0);
 assert(c.step(0xb9000420));assert(c.step(0xb9400422)&&c.read(2)==0x9abcdef0);
 c.write(1,65535);c.write(2,99);assert(!c.step(0xb9400022)&&c.read(2)==99);
 // Signed byte load and SIMD byte load are both supported.
 assert(c.store(65535,0x80,1));assert(c.step(0x39800022)&&c.read(2)==0xffffffffffffff80ULL);assert(c.step(0x3d400022)&&c.simd[2][0]==0x80);for(unsigned i=1;i<16;i++)assert(c.simd[2][i]==0);
}
