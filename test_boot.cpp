#include "app/src/main/cpp/boot_diagnostic.hpp"
#include <cassert>
int main(){
 using namespace kodama;
 auto f=diagnosticNro();auto r=runDiagnosticNro(f);
 assert(r.state==BootResult::Exited&&r.steps==4&&r.x0==45);
 assert(bootDiagnostic().find("PASS:")==0);
 r=runDiagnosticNro(f,1);assert(r.state==BootResult::Limit&&r.steps==1);
 f[0x80]=0;f[0x81]=0;f[0x82]=0;f[0x83]=0x14;
 r=runDiagnosticNro(f,100000);assert(r.state==BootResult::Limit&&r.steps==1000);
 f[0x80]=f[0x81]=f[0x82]=f[0x83]=255;
 r=runDiagnosticNro(f);assert(r.state==BootResult::Fault&&r.steps==1&&r.pc==0x1080);
 f.resize(12);assert(runDiagnosticNro(f).state==BootResult::Rejected);
}
