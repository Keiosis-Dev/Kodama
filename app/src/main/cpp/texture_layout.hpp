#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
// Alternate order is experimental, not a verified Switch 2 hardware profile.
namespace kodama::texture {
enum class Order { Tegra, Alternate };
struct Surface { uint32_t width,height,blockWidth,blockHeight,bytesPerBlock,gobHeight; Order order=Order::Tegra; };
struct Layout { size_t rowBytes=0,rows=0,gobsX=0,linearBytes=0,tiledBytes=0; };
inline size_t ceilDiv(size_t n,size_t d){return n/d+(n%d!=0);}
inline bool layout(const Surface& s,Layout& out){
 constexpr uint64_t cap=64ull*1024*1024;
 if(!s.width||!s.height||s.width>16384||s.height>16384||!s.blockWidth||s.blockWidth>16||!s.blockHeight||s.blockHeight>16||!s.bytesPerBlock||s.bytesPerBlock>16||!s.gobHeight||s.gobHeight>16||(s.gobHeight&(s.gobHeight-1))||(s.order!=Order::Tegra&&s.order!=Order::Alternate))return false;
 Layout l; l.rowBytes=ceilDiv(s.width,s.blockWidth)*s.bytesPerBlock; l.rows=ceilDiv(s.height,s.blockHeight); l.gobsX=ceilDiv(l.rowBytes,64);
 const uint64_t linear=uint64_t(l.rowBytes)*l.rows,tiled=uint64_t(l.gobsX)*ceilDiv(l.rows,8*s.gobHeight)*512*s.gobHeight;
 if(linear>cap||tiled>cap)return false;
 l.linearBytes=static_cast<size_t>(linear);l.tiledBytes=static_cast<size_t>(tiled);out=l;return true;
}
// x is a byte coordinate, y a block row. Each 16-byte sector is contiguous.
inline size_t sectorOffset(const Surface& s,const Layout& l,size_t x,size_t y){
 const size_t group=8*s.gobHeight,base=((y/group)*l.gobsX+x/64)*512*s.gobHeight+((y%group)/8)*512;
 const size_t a=(x>>4)&1,b=(y>>1)&1,middle=s.order==Order::Tegra?(a*32+b*64):(a*64+b*32);
 return base+((x>>5)&1)*256+((y>>2)&1)*128+middle+(y&1)*16+(x&15);
}
inline bool convert(const Surface& s,const std::vector<uint8_t>& input,std::vector<uint8_t>& output,bool toTiled){
 Layout l;if(!layout(s,l)||input.size()!=(toTiled?l.linearBytes:l.tiledBytes))return false;
 std::vector<uint8_t> next(toTiled?l.tiledBytes:l.linearBytes,0);
 for(size_t y=0;y<l.rows;++y)for(size_t x=0;x<l.rowBytes;x+=16){
  size_t count=std::min(size_t(16),l.rowBytes-x),linear=y*l.rowBytes+x,tiled=sectorOffset(s,l,x,y);
  if(tiled>l.tiledBytes||count>l.tiledBytes-tiled)return false;
  if(toTiled)std::copy_n(input.data()+linear,count,next.data()+tiled);else std::copy_n(input.data()+tiled,count,next.data()+linear);
 }
 output.swap(next);return true;
}
inline bool diagnostic(){
 Surface s{19,17,1,1,4,2};Layout l;if(!layout(s,l)||l.linearBytes!=1292||l.tiledBytes!=4096)return false;
 std::vector<uint8_t> linear(l.linearBytes),tiled,back;for(size_t i=0;i<linear.size();++i)linear[i]=static_cast<uint8_t>(i*13+i/17);
 if(!convert(s,linear,tiled,true)||!convert(s,tiled,back,false)||back!=linear)return false;
 if(tiled[32]!=linear[16]||tiled[64]!=linear[152]||tiled[1024]!=linear[64])return false;
 s.order=Order::Alternate;
 return convert(s,linear,tiled,true)&&tiled[64]==linear[16]&&tiled[32]==linear[152]&&convert(s,tiled,back,false)&&back==linear;
}
}
