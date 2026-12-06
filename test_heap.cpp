#include "app/src/main/cpp/nro_loader.hpp"
#include <cassert>
int main(){
 constexpr uint64_t M=Core::heapGranule;
 Core c(8*M); std::vector<uint8_t> f(0x80);
 auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;i++)f[p+i]=v>>(8*i);};
 put(0,0xd4000021); // svc #1
 put(4,0);put(0x10,0x304f524e);put(0x18,0x80);put(0x24,0x80);put(0x28,0x80);put(0x30,0x80);
 std::string e;assert(loadNro(f,c,e));
 c.write(1,M);assert(c.tick()&&c.read(0)==0&&c.read(1)==M);
 uint64_t base=c.read(1),v=99;assert(c.load(base,v,8)&&v==0);
 assert(c.store(base,123,8));assert(!c.canAccess(base,4,Core::Execute));assert(!c.store(base+M,1,8));
 auto svc=[&](uint64_t size){c.write(1,size);assert(c.step(0xd4000021));return c.read(0);};
 assert(svc(2*M)==0&&c.read(1)==base);assert(c.load(base,v,8)&&v==123);assert(c.store(base+M,456,8));
 assert(svc(M)==0&&!c.load(base+M,v,8));assert(svc(2*M)==0&&c.load(base+M,v,8)&&v==0);
 assert(svc(M+1)==0xca01&&c.heapSize==2*M);assert(svc(8*M)==0xd001&&c.heapSize==2*M);
 assert(c.mapRegion(base+3*M,4096,Core::Read));assert(svc(4*M)==0xd401&&c.heapSize==2*M);
 assert(svc(0)==0&&!c.load(base,v,8));assert(svc(M)==0&&c.load(base,v,8)&&v==0);
 assert(!c.step(0xd4000041)); // unsupported SVC
 Core flat;assert(!flat.step(0xd4000021));flat.horizonTestMode=true;flat.write(1,M);assert(flat.step(0xd4000021)&&flat.read(0)==0xd401);
 Core tiny;assert(tiny.mapStack());tiny.horizonTestMode=true;tiny.write(1,M);assert(tiny.step(0xd4000021)&&tiny.read(0)==0xd001);
}
