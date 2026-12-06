#pragma once
#include "core.hpp"
#include <string>
#include <set>
// Deliberately limited host-prelinked MOD0 path for synthetic programs whose
// entry point does NOT relocate itself. No dynamic symbol linking or RELR.
inline bool relocateMod0(Core& c,uint64_t base,uint64_t imageSize,uint64_t mod,std::string& error){
 auto fail=[&](const char* message){error=message;return false;};
 if(base>c.memory.size()||imageSize>c.memory.size()-base||mod>imageSize||imageSize-mod<28||(mod&3))return fail("Invalid MOD0 bounds");
 auto read=[&](uint64_t off,unsigned n,uint64_t& v){return off<=imageSize&&n<=imageSize-off&&c.load(base+off,v,n);};
 uint64_t magic,relative;
 if(!read(mod,4,magic)||magic!=0x30444f4d||!read(mod+4,4,relative))return fail("Invalid MOD0 header");
 int64_t displacement=relative>=0x80000000ULL?int64_t(relative)-0x100000000LL:int64_t(relative);
 int64_t dynamic=int64_t(mod)+displacement;
 if(dynamic<0||(dynamic&7)||uint64_t(dynamic)>=imageSize)return fail("Invalid MOD0 dynamic offset");
 uint64_t rela=0,bytes=0,ent=24,count=0;bool haveRela=false,haveSize=false,haveEnt=false,haveCount=false,terminated=false;
 uint64_t p=uint64_t(dynamic);
 for(unsigned i=0;i<4096;i++,p+=16){
  uint64_t tag,val;if(!read(p,8,tag)||!read(p+8,8,val))return fail("Truncated dynamic table");
  if(tag==0){terminated=true;break;}
  if(tag==7&&!haveRela){rela=val;haveRela=true;}
  else if(tag==8&&!haveSize){bytes=val;haveSize=true;}
  else if(tag==9&&!haveEnt){ent=val;haveEnt=true;}
  else if(tag==0x6ffffff9&&!haveCount){count=val;haveCount=true;}
  else return fail("Unsupported or duplicate dynamic tag");
 }
 if(!terminated||haveRela!=haveSize||ent!=24||bytes%24||bytes/24>65536||count>bytes/24||rela>imageSize||bytes>imageSize-rela||(rela&7))return fail("Invalid RELA table");
 std::vector<std::pair<uint64_t,uint64_t>> changes;std::set<uint64_t> targets;
 for(uint64_t i=0;i<bytes/24;i++){
  uint64_t offset,info,addend;auto r=rela+i*24;
  if(!read(r,8,offset)||!read(r+8,8,info)||!read(r+16,8,addend))return fail("Unreadable RELA entry");
  if(info==0&&i>=count)continue;
  if(info!=1027)return fail("Unsupported AArch64 relocation");
  if((offset&7)||offset>imageSize||8>imageSize-offset||!c.canAccess(base+offset,8,Core::Write)||!targets.insert(offset).second)return fail("Invalid relocation target");
  if(addend>=imageSize)return fail("Relative pointer outside module");
  if(!c.canAccess(base+addend,1,Core::Read))return fail("Relative pointer into unmapped memory");
  // Never allow relocation writes to alter the tables being interpreted.
  auto overlaps=[&](uint64_t begin,uint64_t end){return offset<end&&begin<offset+8;};
  if(overlaps(mod,mod+28)||overlaps(uint64_t(dynamic),p+16)||overlaps(rela,rela+bytes))return fail("Relocation targets metadata");
  changes.emplace_back(base+offset,base+addend);
 }
 for(auto change:changes)c.store(change.first,change.second,8);
 error.clear();return true;
}
