#include "app/src/main/cpp/nro_loader.hpp"
#include <cassert>
int main(){
 Core c;
 // Instruction encodings independently assembled with Clang's AArch64 assembler.
 c.write(1,UINT64_MAX);assert(c.step(0x92089c20)&&c.read(0)==0xff00ff00ff00ff00ULL);
 c.write(1,0x100);assert(c.step(0x32010420)&&c.read(0)==0x80000101);
 c.write(1,UINT64_MAX);assert(c.step(0xd201f020)&&c.read(0)==0x5555555555555555ULL);
 c.cf=c.vf=true;assert(c.step(0x72010020)&&c.read(0)==0x80000000&&c.nf&&!c.zf&&!c.cf&&!c.vf);
 c.write(1,1);assert(c.step(0x72010020)&&c.zf&&!c.nf);
 c.write(1,9);c.write(2,7);c.write(3,2);assert(c.step(0x9b020c20)&&c.read(0)==65);assert(c.step(0x1b028c20)&&c.read(0)==uint32_t(-61));
 c.write(1,UINT64_MAX);c.write(2,2);c.write(3,2);assert(c.step(0x9b020c20)&&c.read(0)==0);
 c.write(1,99);c.write(2,4);assert(c.step(0x9ac20820)&&c.read(0)==24);
 c.write(1,uint64_t(-99));assert(c.step(0x9ac20c20)&&c.read(0)==uint64_t(-24));
 c.write(2,uint64_t(-4));assert(c.step(0x9ac20c20)&&c.read(0)==24);
 c.write(1,1ULL<<63);c.write(2,UINT64_MAX);assert(c.step(0x9ac20c20)&&c.read(0)==1ULL<<63);
 c.write(1,0x80000000);assert(c.step(0x1ac20c20)&&c.read(0)==0x80000000);
 c.write(2,0);assert(c.step(0x9ac20c20)&&c.read(0)==0);assert(c.step(0x9ac20820)&&c.read(0)==0);
 c.write(1,1);c.write(2,65);assert(c.step(0x9ac22020)&&c.read(0)==2);
 c.write(1,0x80000000);c.write(2,33);assert(c.step(0x1ac22420)&&c.read(0)==0x40000000);assert(c.step(0x1ac22820)&&c.read(0)==0xc0000000);
 c.write(1,1);c.write(2,1);assert(c.step(0x9ac22c20)&&c.read(0)==1ULL<<63);
 c.write(2,64);assert(c.step(0x9ac22c20)&&c.read(0)==1);
 auto before=c.read(0);assert(!c.step(0x32410420)&&c.read(0)==before); // N=1 on 32-bit
 assert(!c.step(0x9240fc20)&&c.read(0)==before); // all-ones element reserved
 // Execute the new instructions through the loader and instruction fetch, not only direct step().
 std::vector<uint8_t> f(0xa0);auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;i++)f[p+i]=v>>(8*i);};
 put(0,0x14000020);put(0x10,0x304f524e);put(0x18,0xa0);put(0x24,0xa0);put(0x28,0xa0);put(0x30,0xa0);
 put(0x80,0xd2800121); // MOV X1,#9
 put(0x84,0xd28000e2); // MOV X2,#7
 put(0x88,0xd2800043); // MOV X3,#2
 put(0x8c,0x9b020c20); // MADD X0,X1,X2,X3
 put(0x90,0xd40000e1); // SVC ExitProcess
 std::string error;assert(loadNro(f,c,error));for(int i=0;i<6;i++)assert(c.tick());assert(c.halted&&c.read(0)==65);
}
