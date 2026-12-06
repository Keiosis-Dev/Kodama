#include "app/src/main/cpp/texture_layout.hpp"
#include <cassert>
#include <iostream>
using namespace kodama::texture;
int main(){
 assert(diagnostic());
 for(auto order:{Order::Tegra,Order::Alternate}){
  Surface s{64,8,1,1,1,1,order};Layout l;assert(layout(s,l));assert(l.tiledBytes==512);
  const unsigned classic[8][4]={{0,2,16,18},{1,3,17,19},{4,6,20,22},{5,7,21,23},{8,10,24,26},{9,11,25,27},{12,14,28,30},{13,15,29,31}};
  const unsigned alternate[8][4]={{0,4,16,20},{1,5,17,21},{2,6,18,22},{3,7,19,23},{8,12,24,28},{9,13,25,29},{10,14,26,30},{11,15,27,31}};
  std::vector<uint8_t> raw(512),out;for(size_t i=0;i<raw.size();++i)raw[i]=static_cast<uint8_t>(i/16);
  assert(convert(s,raw,out,false));for(size_t y=0;y<8;++y)for(size_t x=0;x<64;++x)assert(out[y*64+x]==(order==Order::Tegra?classic[y][x/16]:alternate[y][x/16]));
  for(unsigned h:{1,2,4,8,16})for(unsigned w:{1,15,16,17,63,64,65,131})for(unsigned rows:{1,7,8,9,35}){
   Surface t{w,rows,1,1,1,h,order};assert(layout(t,l));std::vector<uint8_t> lin(l.linearBytes),sw,back;for(size_t i=0;i<lin.size();++i)lin[i]=uint8_t(i*31+i/7);
   assert(convert(t,lin,sw,true));assert(convert(t,sw,back,false)&&back==lin);
   std::vector<bool> occupied(l.tiledBytes);for(size_t y=0;y<l.rows;++y)for(size_t x=0;x<l.rowBytes;++x){auto a=sectorOffset(t,l,x,y);assert(a<occupied.size()&&!occupied[a]);occupied[a]=true;assert(sw[a]==lin[y*l.rowBytes+x]);}for(size_t i=0;i<sw.size();++i)if(!occupied[i])assert(sw[i]==0);
  }
 }
 Surface compressed{13,9,4,4,16,1};Layout l;assert(layout(compressed,l)&&l.rowBytes==64&&l.rows==3&&l.linearBytes==192&&l.tiledBytes==512);
 std::vector<uint8_t> a(l.linearBytes,123);assert(convert(compressed,a,a,true)&&a.size()==512);assert(convert(compressed,a,a,false)&&a==std::vector<uint8_t>(192,123));
 std::vector<uint8_t> bad{1},out{5};assert(!convert(compressed,bad,out,true)&&out==std::vector<uint8_t>{5});
 compressed.gobHeight=3;assert(!layout(compressed,l));compressed={16384,16384,1,1,16,16};assert(!layout(compressed,l));compressed.width=0;assert(!layout(compressed,l));
 std::cout<<"Texture layout: sector order, bounds, padded rows, block geometry and round trips passed\n";
}
