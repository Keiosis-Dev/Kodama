#include "app/src/main/cpp/core.hpp"
#include <cassert>
int main(){Core c;c.x[29]=123;c.x[30]=456;assert(c.step(0xa9bf7bfd));assert(c.sp==65520);c.x[29]=0;c.x[30]=0;assert(c.step(0xa8c17bfd));assert(c.sp==65536&&c.x[29]==123&&c.x[30]==456);c.sp=8;assert(!c.step(0xa9bf7bfd));assert(c.sp==8);c.sp=64;c.x[0]=0x123456789;c.x[1]=0xabcdef012;assert(c.step(0x290107e0));c.x[0]=c.x[1]=0;assert(c.step(0x294107e0));assert(c.x[0]==0x23456789&&c.x[1]==0xbcdef012);}
