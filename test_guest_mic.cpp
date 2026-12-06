#include "app/src/main/cpp/mic_bridge.hpp"
#include <cassert>
int main(){
 Core c;c.horizonTestMode=true;assert(c.mapRegion(0x2000,8192,3));assert(c.mapRegion(0x4000,4096,3));assert(c.mapRegion(0x5000,4096,1));
 assert(c.store(0x2000,0x003a6d73,4));uint32_t sm=0;assert(c.connectPort(0x2000,sm)==0);
 auto mgr=[&](bool init){std::fill(c.memory.begin()+0x3000,c.memory.begin()+0x4000,0);c.store(0x3000,4,4);c.store(0x3004,10|(init?0x80000000u:0),4);if(init)c.store(0x3008,1,4);uint64_t p=init?0x3020:0x3010;c.store(p,0x49434653,4);c.store(p+8,init?0:1,4);if(!init)c.store(p+16,0x63696d3a766aULL,8);return c.sendUserRequest(0x3000,4096,sm);};
 assert(mgr(false)!=0&&mgr(true)==0&&mgr(false)==0);uint64_t h=0;assert(c.load(0x300c,h,4));
 int16_t a[]={-32768,-1,0,32767};assert(c.feedMic(a,4)==0&&!micRequest(c,h,0));c.enableHostMic(true);assert(micRequest(c,h,0));assert(c.feedMic(a,4)==4);
 auto second=c.openSession(Core::Service::JoyMic);assert(!micRequest(c,second,0)&&!micRequest(c,second,1,0x4000,4));
 assert(!micRequest(c,h,1,0x3000,4)&&!micRequest(c,h,1,0x5000,4)&&!micRequest(c,h,1,0x4001,4)&&!micRequest(c,h,1,0x4000,2049)&&c.mic.count==4);
 assert(micRequest(c,h,1,0x4000,6));uint64_t got=0;assert(c.load(0x3020,got,8)&&got==4);for(unsigned i=0;i<6;++i){assert(c.load(0x4000+2*i,got,2)&&got==(i<4?uint16_t(a[i]):0));}
 std::array<int16_t,GuestPcm::capacity> big{};big[0]=17;big[4]=42;assert(c.feedMic(big.data(),big.size())==big.size()&&c.feedMic(a,4)==4&&c.mic.dropped==4);assert(micRequest(c,h,1,0x4000,1)&&c.load(0x4000,got,2)&&got==42);
 assert(micRequest(c,h,2)&&c.mic.count==0&&c.feedMic(a,4)==0);assert(micRequest(c,second,0));assert(c.feedMic(a,4)==4&&c.closeHandle(second)==0&&c.mic.count==0);
 assert(micRequest(c,h,0)&&c.feedMic(a,4)==4);c.enableHostMic(false);assert(c.mic.count==0&&!micRequest(c,h,1,0x4000,4));assert(micRoundTrip(a,4)&&!micRoundTrip(a,0));
}
