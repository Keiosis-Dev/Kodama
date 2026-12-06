#include "app/src/main/cpp/nso_loader.hpp"
#include <cassert>
int main(){
 std::vector<uint8_t> f(0x111);auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;i++)f[p+i]=v>>(8*i);};
 put(0,0x304f534e);put(0xc,1);put(0x10,0x100);put(0x18,8);put(0x20,0x109);put(0x24,0x100);put(0x28,4);put(0x30,0x10d);put(0x34,0x200);put(0x38,4);put(0x3c,16);put(0x60,9);put(0x64,4);put(0x68,4);
 f[0x100]=0x80;put(0x101,0xd2800540);put(0x105,0xd40000e1);put(0x109,0x12345678);put(0x10d,0xabcdef01);
 Core c;std::string e;assert(loadNso(f,c,e));assert(c.tick()&&c.read(0)==42);assert(c.tick()&&c.halted);uint64_t v;assert(c.load(0x1100,v,4)&&v==0x12345678);assert(c.load(0x1204,v,8)&&v==0);
 f[0x100]=0xff;assert(!loadNso(f,c,e)&&c.halted);f[0x100]=0x80;put(0x3c,0xffffffff);assert(!loadNso(f,c,e));put(0x3c,16);put(0xc,8);assert(!loadNso(f,c,e));put(0xc,1);put(0x34,0x100);assert(!loadNso(f,c,e));put(0x34,0x200);f.pop_back();assert(!loadNso(f,c,e));
 uint8_t b[]={0x10,'a',1,0,0x50,'b','c','d','e','f'},d[10]{};assert(decodeNsoBlock(b,sizeof b,d,10));assert(d[4]=='a'&&d[5]=='b'&&d[9]=='f');b[2]=0;assert(!decodeNsoBlock(b,sizeof b,d,10));
}
