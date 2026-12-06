#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <algorithm>
// Single emulation-thread stereo PCM16 queue. Frames are always atomic.
struct GuestAudioOut {
 static constexpr size_t capacity=4096,maxWrite=2048;
 std::array<int16_t,capacity*2> data{};
 size_t head=0,count=0;
 void clear(){data.fill(0);head=count=0;}
 bool push(int16_t l,int16_t r){if(count==capacity)return false;size_t p=((head+count)%capacity)*2;data[p]=l;data[p+1]=r;++count;return true;}
 size_t drain(int16_t* out,size_t frames){
  if(!out||frames>capacity)return 0;
  size_t n=std::min(frames,count);
  for(size_t i=0;i<n;++i){out[2*i]=data[2*head];out[2*i+1]=data[2*head+1];data[2*head]=data[2*head+1]=0;head=(head+1)%capacity;--count;}
  std::fill(out+2*n,out+2*frames,0);return n;
 }
};
