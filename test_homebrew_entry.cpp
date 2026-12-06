#include "app/src/main/cpp/file_boot.hpp"
#include <cassert>
static uint64_t get(Core& c,uint64_t p,unsigned n){uint64_t v=0;assert(c.load(p,v,n));return v;}
int main(){using namespace kodama;
 auto f=diagnosticNro();Core c(Core::maxMemory);std::string e;
 assert(loadNro(f,c,e)&&prepareStandaloneEntry(c,true));
 auto a=c.read(0);assert(a==c.tlrBase&&c.read(1)==UINT64_MAX&&c.read(30)==0);
 assert(get(c,a,4)==1&&get(c,a+4,4)==0&&get(c,a+8,8)==standaloneMainHandle&&get(c,a+16,8)==0);
 assert(get(c,a+24,8)==0&&get(c,a+32,8)==0&&get(c,a+40,8)==0);
 assert(c.threadLocalAddress(0)==a+Core::tlrSize&&get(c,c.threadLocalAddress(0),8)==0);
 c.write(1,standaloneMainHandle);assert(c.step(0xd4000181)&&c.read(0)==0&&c.read(1)==44);
 assert(c.setHeapSize(Core::heapGranule)==0&&c.heapBase+c.heapSize<=c.tlrBase);
 assert(!prepareStandaloneEntry(c,true));
 Core n;assert(n.mapStack());n.horizonTestMode=true;assert(prepareStandaloneEntry(n,false));
 assert(n.read(0)==0&&n.read(1)==standaloneMainHandle&&n.read(30)==0);
 // NRO with MOD0 header. Guest startup reads config handle and exits with it.
 // The pointer in data remains unrelocated in guest-managed mode.
 std::vector<uint8_t> m(0xc8);auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;++i)m[p+i]=v>>(8*i);};
 put(0,0x14000020);put(4,0x90);put(0x10,0x304f524e);put(0x18,0xc8);
 put(0x24,0xb0);put(0x28,0xb0);put(0x2c,0x10);put(0x30,0xc0);put(0x34,8);
 put(0x80,0xf9400400); // ldr x0,[x0,#8]
 put(0x84,0xd40000e1); // exit
 put(0x90,0x30444f4d);put(0xc0,0x80);
 Core g(Core::maxMemory);assert(!loadNro(m,g,e));assert(loadNro(m,g,e,NroRelocation::GuestStartup));
 assert(get(g,0x10c0,8)==0x80);
 auto result=runFileBoot(m);assert(result.state==BootResult::Exited&&result.x0==standaloneMainHandle&&result.steps==3);
 put(0x90,0);assert(runFileBoot(m).state==BootResult::Rejected);
 put(0x90,0x30444f4d);put(4,0x91);assert(runFileBoot(m).state==BootResult::Rejected);
 put(4,0xfffffffcu);assert(runFileBoot(m).state==BootResult::Rejected);
 put(4,0xc0);assert(runFileBoot(m).state==BootResult::Rejected);
 // Exercise a real ARM64 guest-managed relative relocation. The original
 // guest instruction words were assembled with clang for AArch64.
 m.assign(0x148,0);put(0,0x14000020);put(4,0xb0);put(0x10,0x304f524e);put(0x18,0x148);
 put(0x24,0xd0);put(0x28,0xd0);put(0x2c,0x70);put(0x30,0x140);put(0x34,8);
 const uint32_t code[]={0x10fffc02,0x100003e3,0xf9400064,0xf9400865,0x8b040044,0x8b050045,0xf9000085,0xf9400085,0xb94000a0,0xd40000e1};
 for(size_t i=0;i<10;++i)put(0x80+4*i,code[i]);
 put(0xb0,0x30444f4d);put(0xb4,0x20);
 // Dynamic RELA metadata (guest test routine knows the single entry location).
 put(0xd0,7);put(0xd8,0x100);put(0xe0,8);put(0xe8,24);
 put(0x100,0x140);put(0x108,1027);put(0x110,0x120);put(0x120,73);
 result=runFileBoot(m);assert(result.state==BootResult::Exited&&result.x0==73&&result.steps==11);
 // Attempting to relocate into read-only text faults at the guest STR.
 put(0x100,0x80);result=runFileBoot(m);assert(result.state==BootResult::Fault&&result.pc==0x1098);
}
