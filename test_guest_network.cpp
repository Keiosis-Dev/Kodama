#include "app/src/main/cpp/network_bridge.hpp"
#include <cassert>
int main(){
 Core c;auto h=setupNet(c);assert(h);auto other=c.openSession(Core::Service::JoyNet);assert(!netRequest(c,other,0));
 assert(c.mapRegion(0x5000,4096,Core::Read));uint8_t data[]={0,255,42,17};GuestNetwork::Packet packet;
 std::copy_n(data,4,c.memory.begin()+0x4000);
 assert(!netRequest(c,other,1,0x4000,4)&&!netRequest(c,h,1,0x3000,4)&&!netRequest(c,h,1,0x4000,4097));
 for(size_t i=0;i<GuestNetwork::capacity;i++)assert(netRequest(c,h,1,0x4000,4));
 assert(!netRequest(c,h,1,0x4000,4));
 for(size_t i=0;i<GuestNetwork::capacity;i++)assert(c.drainNet(packet)&&packet.sender==0&&packet.size==4&&std::equal(data,data+4,packet.data.begin()));
 assert(!c.drainNet(packet)&&!c.feedNet(0,data,4)&&c.feedNet(7,data,4)&&c.feedNet(9,data,4));
 assert(!netRequest(c,h,2,0x5000,4)&&!netRequest(c,h,2,0x4000,3)&&c.netIn.count==2);
 uint64_t info=0;assert(netRequest(c,h,2,0x4000,4)&&c.load(0x3020,info,8)&&info==((7ULL<<32)|4));
 assert(std::equal(data,data+4,c.memory.begin()+0x4000));assert(netRequest(c,h,2,0x4000,4)&&c.load(0x3020,info,8)&&info==((9ULL<<32)|4));
 assert(netRequest(c,h,2,0x4000,4)&&c.load(0x3020,info,8)&&info==0);
 assert(c.feedNet(7,data,4)&&netRequest(c,h,1,0x4000,4)&&c.closeHandle(h)==0&&c.netIn.count==0&&c.netOut.count==0);
 assert(netRequest(c,other,0)&&c.feedNet(7,data,4));c.enableHostNet(false);assert(!c.feedNet(7,data,4)&&!netRequest(c,other,2,0x4000,4)&&c.netIn.count==0);
 assert(guestSend(data,4,packet)&&packet.size==4);uint8_t out[4]={};assert(guestReceive(42,data,4,out)&&std::equal(data,data+4,out)&&!guestReceive(0,data,4,out));
}
