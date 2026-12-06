#pragma once
#include "core.hpp"
// Diagnostic only: one isolated guest Core for a bounded batch, no persisted audio.
inline bool micRequest(Core& c,uint32_t handle,unsigned cmd,uint64_t dest=0,uint64_t count=0){
 constexpr uint64_t ipc=0x3000;
 std::fill(c.memory.begin()+ipc,c.memory.begin()+ipc+4096,0);
 c.store(ipc,4,4);c.store(ipc+4,cmd==1?10:8,4);
 c.store(ipc+16,0x49434653,4);c.store(ipc+24,cmd,4);
 if(cmd==1){c.store(ipc+32,dest,8);c.store(ipc+40,count,8);}
 c.write(0,ipc);c.write(1,4096);c.write(2,handle);
 return c.step(0xd4000441)&&c.read(0)==0;
}
inline bool micRoundTrip(const int16_t* input,size_t n){
 if(!input||!n||n>GuestPcm::maxRead)return false;
 Core c;c.horizonTestMode=true;
 if(!c.mapRegion(0x3000,8192,Core::Read|Core::Write))return false;
 c.enableHostMic(true);auto h=c.openSession(Core::Service::JoyMic);
 bool ok=h&&micRequest(c,h,0)&&c.feedMic(input,n)==n&&micRequest(c,h,1,0x4000,n);
 uint64_t got=0;ok=ok&&c.load(0x3020,got,8)&&got==n;
 for(size_t i=0;ok&&i<n;++i){uint64_t sample=0;ok=c.load(0x4000+i*2,sample,2)&&sample==uint16_t(input[i]);}
 c.enableHostMic(false);std::fill(c.memory.begin(),c.memory.end(),0);return ok;
}
