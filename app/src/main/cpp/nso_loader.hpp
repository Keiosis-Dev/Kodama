#pragma once
#include "core.hpp"
#include <vector>
#include <string>
// Bounded raw LZ4 block decoder; no frame or dictionary support.
inline bool decodeNsoBlock(const uint8_t* p,size_t n,uint8_t* dst,size_t cap){
 size_t i=0,o=0;
 auto length=[&](size_t& v){if(v!=15)return true;unsigned b;do{if(i==n)return false;b=p[i++];if(b>cap||v>cap-b)return false;v+=b;}while(b==255);return true;};
 while(i<n){unsigned token=p[i++];size_t lit=token>>4;if(!length(lit)||lit>n-i||lit>cap-o)return false;for(size_t j=0;j<lit;j++)dst[o++]=p[i++];if(i==n)return o==cap;if(n-i<2)return false;size_t offset=p[i]|(size_t(p[i+1])<<8);i+=2;if(!offset||offset>o)return false;size_t m=token&15;if(!length(m)||cap-o<4||m>cap-o-4)return false;m+=4;for(size_t j=0;j<m;j++){dst[o]=dst[o-offset];o++;}}
 return o==cap;
}
// Restricted NSO0 segment loader for native tests only. No relocations or hash verification.
inline bool loadNso(const std::vector<uint8_t>& f,Core& out,std::string& error){
 auto fail=[&](const char* s){error=s;return false;};
 auto get=[&](size_t p){uint64_t v=0;for(unsigned i=0;i<4;i++)v|=uint64_t(f[p+i])<<(8*i);return v;};
 if(f.size()<0x100||get(0)!=0x304f534e||get(4)!=0)return fail("Invalid NSO0 header");
 auto flags=get(0xc);if(flags&~7ULL)return fail("Unsupported NSO flags (hash verification not implemented)");
 const uint64_t base=0x1000,limit=out.memory.size()-Core::stackSize;
 uint64_t end=0,fileEnd=0x100;
 for(unsigned i=0;i<3;i++){
  auto off=get(0x10+i*0x10),addr=get(0x14+i*0x10),len=get(0x18+i*0x10),packed=get(0x60+i*4);
  if((addr&3)||addr<end||addr>limit-base||len>limit-base-addr||off<fileEnd||off>f.size()||packed>f.size()-off)return fail("Invalid NSO segment bounds");
  if(i==0&&(addr!=0||len<4))return fail("Invalid NSO text segment");
  if(!(flags&(1u<<i))&&packed!=len)return fail("Invalid NSO raw segment size");
  end=addr+len;fileEnd=off+packed;
 }
 if(get(0x3c)>limit-base-end)return fail("NSO BSS exceeds guest memory");
 Core next(out.memory.size());
 for(unsigned i=0;i<3;i++){
  auto off=get(0x10+i*0x10),addr=get(0x14+i*0x10),len=get(0x18+i*0x10),packed=get(0x60+i*4);
  if(len&&!next.mapRegion(base+addr,len,i==0?Core::Read|Core::Execute:i==1?Core::Read:Core::Read|Core::Write))return fail("Invalid NSO memory map");
  auto dst=next.memory.data()+base+addr;
  if(flags&(1u<<i)){if(!decodeNsoBlock(f.data()+off,packed,dst,len))return fail("Invalid NSO compressed block");}
  else {if(packed!=len)return fail("Invalid NSO raw segment size");for(uint64_t j=0;j<len;j++)dst[j]=f[off+j];}
 }
 if(get(0x3c)&&!next.mapRegion(base+end,get(0x3c),Core::Read|Core::Write))return fail("Invalid NSO BSS map");
 if(!next.mapStack())return fail("Invalid NSO stack");
 next.pc=base;next.horizonTestMode=true;out=std::move(next);error.clear();return true;
}
