#pragma once
#include "core.hpp"
inline bool audioRequest(Core& c,uint32_t handle,unsigned cmd,uint64_t src=0,uint64_t frames=0){
 constexpr uint64_t ipc=0x3000;
 std::fill(c.memory.begin()+ipc,c.memory.begin()+ipc+4096,0);
 c.store(ipc,4,4);c.store(ipc+4,cmd==1?10:8,4);
 c.store(ipc+16,0x49434653,4);c.store(ipc+24,cmd,4);
 if(cmd==1){c.store(ipc+32,src,8);c.store(ipc+40,frames,8);}
 c.write(0,ipc);c.write(1,4096);c.write(2,handle);
 return c.step(0xd4000441)&&c.read(0)==0;
}
// Diagnostic PCM round-trip through guest memory and the private IPC service.
inline bool audioRoundTrip(const int16_t* input,int16_t* output,size_t frames){
 if(!input||!output||!frames||frames>GuestAudioOut::maxWrite)return false;
 Core c;c.horizonTestMode=true;
 if(!c.mapRegion(0x3000,4096,3)||!c.mapRegion(0x4000,8192,3))return false;
 c.enableHostAudio(true);auto h=c.openSession(Core::Service::JoyAudioOut);
 if(!h||!audioRequest(c,h,0))return false;
 for(size_t i=0;i<frames*2;++i)if(!c.store(0x4000+i*2,uint16_t(input[i]),2))return false;
 bool ok=audioRequest(c,h,1,0x4000,frames)&&c.drainAudio(output,frames)==frames;
 c.enableHostAudio(false);return ok;
}
