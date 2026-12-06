#include "app/src/main/cpp/audio_out_bridge.hpp"
#include <cassert>
int main(){
 Core c;c.horizonTestMode=true;assert(c.mapRegion(0x3000,4096,3)&&c.mapRegion(0x4000,8192,3)&&c.mapRegion(0x6000,4096,2));
 auto h=c.openSession(Core::Service::JoyAudioOut),other=c.openSession(Core::Service::JoyAudioOut);
 assert(!audioRequest(c,h,0));c.enableHostAudio(true);assert(audioRequest(c,h,0)&&!audioRequest(c,other,0));
 int16_t in[]={-32768,32767,-1,0,17,-42},out[8]={};
 for(unsigned i=0;i<6;++i)assert(c.store(0x4000+i*2,uint16_t(in[i]),2));
 assert(!audioRequest(c,h,1,0x4001,1)&&!audioRequest(c,h,1,0x3000,1)&&!audioRequest(c,h,1,0x6000,1)&&!audioRequest(c,h,1,0x4000,2049));
 assert(!audioRequest(c,other,1,0x4000,3)&&c.audioOut.count==0);
 assert(audioRequest(c,h,1,0x4000,3));uint64_t got=0;assert(c.load(0x3020,got,8)&&got==3);
 assert(c.drainAudio(out,4)==3&&std::equal(in,in+6,out)&&out[6]==0&&out[7]==0);
 assert(audioRequest(c,h,1,0x4000,2048)&&audioRequest(c,h,1,0x4000,2048));assert(!audioRequest(c,h,1,0x4000,1)&&c.audioOut.count==4096);
 assert(c.drainAudio(out,3)==3&&audioRequest(c,h,1,0x4000,3)&&c.audioOut.count==4096);
 assert(audioRequest(c,h,2)&&c.audioOut.count==0);assert(audioRequest(c,other,0)&&audioRequest(c,other,1,0x4000,3)&&c.closeHandle(other)==0&&c.audioOut.count==0);
 assert(audioRequest(c,h,0)&&audioRequest(c,h,1,0x4000,3));c.enableHostAudio(false);assert(c.audioOut.count==0&&!audioRequest(c,h,1,0x4000,3));
 assert(audioRoundTrip(in,out,3)&&std::equal(in,in+6,out)&&!audioRoundTrip(in,out,0));
}
