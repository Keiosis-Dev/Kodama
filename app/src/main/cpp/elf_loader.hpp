#pragma once
#include "core.hpp"
#include <vector>
#include <string>
// Experimental bare-metal ELF64 loader. Not a Horizon executable loader.
inline bool loadElf(const std::vector<uint8_t>& f, Core& out, std::string& error){
 auto fail=[&](const char* s){error=s;return false;};
 auto get=[&](size_t p,unsigned n){uint64_t v=0;for(unsigned i=0;i<n;i++)v|=uint64_t(f[p+i])<<(i*8);return v;};
 if(f.size()<64||get(0,4)!=0x464c457f||f[4]!=2||f[5]!=1||f[6]!=1||get(16,2)!=2||get(18,2)!=183||get(20,4)!=1||get(52,2)!=64)return fail("Expected little-endian AArch64 ELF64 executable");
 uint64_t entry=get(24,8), ph=get(32,8), size=get(54,2), count=get(56,2);
 if(size!=56||!count||ph>f.size()||count>(f.size()-ph)/size)return fail("Invalid program header table");
 Core next(out.memory.size()); bool executable=false; std::vector<std::pair<uint64_t,uint64_t>> ranges;
 for(uint64_t i=0;i<count;i++){
 size_t p=ph+i*size;auto type=get(p,4);if(type==2||type==3)return fail("Dynamic ELF unsupported");if(type!=1)continue;
 auto flags=get(p+4,4),offset=get(p+8,8),addr=get(p+16,8),fs=get(p+32,8),ms=get(p+40,8);
 if(fs>ms||offset>f.size()||fs>f.size()-offset||addr>next.memory.size()-4096||ms>next.memory.size()-4096-addr)return fail("Segment outside file or guest memory");
 for(auto r:ranges)if(ms&&addr<r.second&&r.first<addr+ms)return fail("Overlapping segments");
 if(ms){ranges.emplace_back(addr,addr+ms);unsigned perms=((flags&4)?unsigned(Core::Read):0u)|((flags&2)?unsigned(Core::Write):0u)|((flags&1)?unsigned(Core::Execute):0u);if(!next.mapRegion(addr,ms,perms))return fail("Invalid ELF memory permissions");}
 for(uint64_t j=0;j<fs;j++)next.memory[addr+j]=f[offset+j];
 if((flags&1)&&entry>=addr&&entry-addr<fs&&fs-(entry-addr)>=4)executable=true;
 }
 if(!executable||(entry&3))return fail("Invalid executable entry point");
 if(!next.mapStack())return fail("Invalid ELF stack");
 next.pc=entry;out=std::move(next);error.clear();return true;
}
