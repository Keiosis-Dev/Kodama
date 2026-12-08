#pragma once
#include "core.hpp"
#include "mod0_reloc.hpp"
#include <vector>
#include <string>
// Restricted NRO loader. Host pre-relocation and guest self-relocation are distinct modes.
enum class NroRelocation { Reject, HostTest, GuestStartup };
inline bool loadNro(const std::vector<uint8_t>& f,Core& out,std::string& error,NroRelocation relocation=NroRelocation::Reject){
 auto fail=[&](const char* s){error=s;return false;};
 auto get=[&](size_t p){uint64_t v=0;for(unsigned i=0;i<4;i++)v|=uint64_t(f[p+i])<<(8*i);return v;};
 if(f.size()<0x80||get(0x10)!=0x304f524e||get(0x14)!=0)return fail("Invalid NRO0 header or version");
 auto size=get(0x18),bss=get(0x38);
 const uint64_t base=0x1000,limit=out.memory.size()-Core::stackSize;
 if(size<0x80||size>f.size()||size>limit-base||bss>limit-base-size)return fail("NRO exceeds guest memory or file bounds");
 if(get(4)!=0&&relocation==NroRelocation::Reject)return fail("MOD0 startup requires an explicit relocation mode");
 uint64_t end=0;
 for(unsigned i=0;i<3;i++){
  auto off=get(0x20+i*8),len=get(0x24+i*8);
  if(off>size||len>size-off||off<end||(off&3))return fail("Invalid NRO segment layout");
  if(i==0&&(off!=0||len<0x80))return fail("Invalid NRO text segment");
  end=off+len;
 }
 if(end!=size)return fail("Unsupported NRO trailing image layout");
 Core next(out.memory.size());
 for(unsigned i=0;i<3;i++){
  auto off=get(0x20+i*8),len=get(0x24+i*8);
  if(len&&!next.mapRegion(base+off,len,i==0?Core::Read|Core::Execute:i==1?Core::Read:Core::Read|Core::Write))return fail("Invalid NRO memory map");
  std::copy_n(f.begin()+off,len,next.memory.begin()+base+off);
 }
 if(bss&&!next.mapRegion(base+size,bss,Core::Read|Core::Write))return fail("Invalid NRO BSS map");
 if(get(4)){
  if(relocation==NroRelocation::HostTest){if(!relocateMod0(next,base,size+bss,get(4),error))return false;}
  else {
   const auto mod=get(4);uint64_t magic=0;
   // Only check the header here; the guest startup code owns relocation.
   if((mod&3)||mod>size||size-mod<28||!next.canAccess(base+mod,28,Core::Read)||!next.load(base+mod,magic,4)||magic!=0x30444f4d)return fail("Invalid guest MOD0 header");
  }
 }
 if(!next.mapStack())return fail("Invalid NRO stack");
 next.pc=base;next.horizonTestMode=true;out=std::move(next);error.clear();return true;
}
