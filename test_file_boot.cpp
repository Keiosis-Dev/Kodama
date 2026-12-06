#include "app/src/main/cpp/file_boot.hpp"
#include <cassert>
int main(){using namespace kodama;
 auto f=diagnosticNro();auto r=runFileBoot(f);
 assert(r.state==BootResult::Exited&&r.steps==4&&r.x0==45);
 assert(fileBootReport(f).find("Guest halted")==0);
 assert(runFileBoot(f,0).state==BootResult::Limit);
 f[0x80]=0;f[0x81]=0;f[0x82]=0;f[0x83]=0x14;
 r=runFileBoot(f,200000);assert(r.state==BootResult::Limit&&r.steps==fileBootBudget);
 f[0x80]=f[0x81]=f[0x82]=f[0x83]=255;
 r=runFileBoot(f);assert(r.state==BootResult::Fault&&r.pc==0x1080);
 f.resize(12);assert(runFileBoot(f).state==BootResult::Rejected);
 std::vector<uint8_t> n(0x111);auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;i++)n[p+i]=v>>(8*i);};
 put(0,0x304f534e);put(0xc,1);put(0x10,0x100);put(0x18,8);put(0x20,0x109);put(0x24,0x100);put(0x28,4);put(0x30,0x10d);put(0x34,0x200);put(0x38,4);put(0x3c,16);put(0x60,9);put(0x64,4);put(0x68,4);
 n[0x100]=0x80;put(0x101,0xd2800540);put(0x105,0xd40000e1);
 r=runFileBoot(n);assert(r.state==BootResult::Exited&&r.steps==2&&r.x0==42);
 n[0x100]=0xff;assert(runFileBoot(n).state==BootResult::Rejected);
 assert(runFileBoot(std::vector<uint8_t>(fileBootMax+1)).state==BootResult::Rejected);
 assert(runFileBoot(std::vector<uint8_t>{}).state==BootResult::Rejected);
}
