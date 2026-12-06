#pragma once
#include "core.hpp"
inline bool netRequest(Core& c,uint32_t h,unsigned cmd,uint64_t ptr=0,uint64_t n=0){
 constexpr uint64_t page=0x3000;std::fill(c.memory.begin()+page,c.memory.begin()+page+4096,0);
 c.store(page,4,4);c.store(page+4,cmd==1||cmd==2?10:8,4);c.store(page+16,0x49434653,4);c.store(page+24,cmd,4);
 if(cmd==1||cmd==2){c.store(page+32,ptr,8);c.store(page+40,n,8);}
 c.write(0,page);c.write(1,4096);c.write(2,h);return c.step(0xd4000441)&&c.read(0)==0;
}
inline uint32_t setupNet(Core& c){c.horizonTestMode=true;if(!c.mapRegion(0x3000,4096,3)||!c.mapRegion(0x4000,4096,3))return 0;c.enableHostNet(true);auto h=c.openSession(Core::Service::JoyNet);return h&&netRequest(c,h,0)?h:0;}
inline bool guestSend(const uint8_t* data,size_t n,GuestNetwork::Packet& packet){if(!data||!n||n>GuestNetwork::maxPayload)return false;Core c;auto h=setupNet(c);if(!h)return false;std::copy_n(data,n,c.memory.begin()+0x4000);return netRequest(c,h,1,0x4000,n)&&c.drainNet(packet)&&packet.size==n;}
inline bool guestReceive(uint32_t sender,const uint8_t* data,size_t n,uint8_t* out){if(!out)return false;Core c;auto h=setupNet(c);uint64_t info=0;if(!h||!c.feedNet(sender,data,n)||!netRequest(c,h,2,0x4000,n)||!c.load(0x3020,info,8)||info!=((uint64_t(sender)<<32)|n))return false;std::copy_n(c.memory.begin()+0x4000,n,out);return true;}
