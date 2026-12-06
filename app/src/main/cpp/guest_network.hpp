#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <algorithm>
// Single emulation thread. Host controls all network access and sender IDs.
struct GuestNetwork {
 static constexpr size_t maxPayload=4096,capacity=8;
 struct Packet {uint32_t sender=0;size_t size=0;std::array<uint8_t,maxPayload> data{};};
 std::array<Packet,capacity> packets{};size_t head=0,count=0;
 void clear(){for(auto& p:packets)p=Packet{};head=count=0;}
 bool push(uint32_t sender,const uint8_t* data,size_t n){if(!data||!n||n>maxPayload||count==capacity)return false;auto& p=packets[(head+count)%capacity];p.sender=sender;p.size=n;std::copy_n(data,n,p.data.begin());++count;return true;}
 const Packet* peek()const{return count?&packets[head]:nullptr;}
 void pop(){if(count){packets[head]=Packet{};head=(head+1)%capacity;--count;}}
};
