#include "app/src/main/cpp/nro_loader.hpp"
#include <cassert>
int main(){
 std::vector<uint8_t> f(0xa0);auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;i++)f[p+i]=v>>(i*8);};
 put(0,0x14000020);put(0x10,0x304f524e);put(0x18,0xa0);put(0x24,0x90);put(0x28,0x90);put(0x2c,8);put(0x30,0x98);put(0x34,8);put(0x38,16);
 put(0x80,0xd2800540);put(0x84,0xd40000e1);
 Core c;std::string e;assert(loadNro(f,c,e));assert(c.pc==0x1000);assert(c.tick()&&c.pc==0x1080);assert(c.tick()&&c.read(0)==42);assert(c.tick()&&c.halted);assert(!c.tick());assert(c.memory[0x10a0]==0);
 put(4,8);assert(!loadNro(f,c,e)&&c.halted);put(4,0);put(0x38,0xffffffff);assert(!loadNro(f,c,e));put(0x38,16);put(0x28,0x80);assert(!loadNro(f,c,e));put(0x28,0x90);f.resize(0x90);assert(!loadNro(f,c,e));
 Core q;assert(!q.step(0xd40000e1));q.horizonTestMode=true;assert(!q.step(0xd4000041)&&!q.halted);
}
