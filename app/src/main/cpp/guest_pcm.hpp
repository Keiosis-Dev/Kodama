#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstddef>
// Single emulation-thread queue. Host capture must hand samples to that thread.
struct GuestPcm {
 static constexpr size_t capacity=12000, maxRead=2048;
 std::array<int16_t,capacity> data{};
 size_t head=0,count=0;
 uint64_t dropped=0;
 void clear(){data.fill(0);head=count=0;dropped=0;}
 void push(const int16_t* samples,size_t n){
  for(size_t i=0;i<n;++i){if(count==capacity){data[head]=samples[i];head=(head+1)%capacity;++dropped;}else{data[(head+count)%capacity]=samples[i];++count;}}
 }
 int16_t pop(){if(!count)return 0;auto s=data[head];data[head]=0;head=(head+1)%capacity;--count;return s;}
};
