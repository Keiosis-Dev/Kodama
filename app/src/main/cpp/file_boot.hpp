#pragma once
#include "boot_diagnostic.hpp"
#include "nso_loader.hpp"
#include "homebrew_entry.hpp"
#include <iomanip>
namespace kodama {
// Standalone interpreter diagnostic. Optional isolated save blob, no host paths, graphics or game session.
constexpr size_t fileBootMax=8*1024*1024;
constexpr unsigned fileBootBudget=100000;
inline BootResult runFileBoot(const std::vector<uint8_t>& f,unsigned budget=fileBootBudget,const std::vector<uint8_t>* initialSave=nullptr,std::vector<uint8_t>* updatedSave=nullptr){
 if(updatedSave)updatedSave->clear();
 if(f.size()>fileBootMax)return {BootResult::Rejected,0,0,0,"File exceeds 8 MiB diagnostic limit"};
 auto magic=[&](size_t p,const char* text){return p<=f.size()&&f.size()-p>=4&&std::equal(f.begin()+p,f.begin()+p+4,text);};
 const bool nro=magic(0x10,"NRO0"),nso=magic(0,"NSO0");
 if(nro==nso)return {BootResult::Rejected,0,0,0,"Expected an unambiguous NRO0 or NSO0 executable; game packages are not supported"};
 Core c(Core::maxMemory);std::string error;
 if(!(nro?loadNro(f,c,error,NroRelocation::GuestStartup):loadNso(f,c,error)))return {BootResult::Rejected,0,0,0,error};
 if(!prepareStandaloneEntry(c,nro))return {BootResult::Rejected,0,0,0,"No space for guest startup context"};
 if(initialSave&&!c.save.initialize(*initialSave))return {BootResult::Rejected,0,0,0,"Save exceeds 1 MiB diagnostic limit"};
 unsigned steps=0;
 for(;steps<std::min(budget,fileBootBudget)&&!c.halted;steps++){
  if(!c.tick())return {BootResult::Fault,steps,c.pc,c.read(0),c.stalled?"Guest scheduler stalled":"Unsupported instruction, service or invalid memory access"};
 }
 if(c.halted&&updatedSave&&c.save.dirty)*updatedSave=std::move(c.save.committed);
 return {c.halted?BootResult::Exited:BootResult::Limit,steps,c.pc,c.read(0),c.halted?"Guest halted":"Instruction budget reached"};
}
inline std::string formatBootReport(const BootResult& r){const char* states[]={"Guest halted","Loader rejected file","Execution stopped","Instruction limit"};
 std::ostringstream s;s<<states[r.state]<<"\nCompleted instructions: "<<r.steps<<"\nPC: 0x"<<std::hex<<r.pc<<"\nX0: 0x"<<r.x0<<"\n"<<r.detail;
 return s.str();
}
inline std::string fileBootReport(const std::vector<uint8_t>& f){return formatBootReport(runFileBoot(f));}
}
