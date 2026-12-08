#include "app/src/main/cpp/elf_loader.hpp"
#include "app/src/main/cpp/file_boot.hpp"
#include <cassert>
#include <random>
static void put(std::vector<uint8_t>& f,size_t p,uint64_t v,unsigned n=4){for(unsigned i=0;i<n;++i)f.at(p+i)=uint8_t(v>>(8*i));}
int main(){
 // Deliberately reverse the segment table; guest ranges still need to be sorted.
 constexpr unsigned count=8192;const size_t data=64+56*count;
 std::vector<uint8_t> f(data+4);put(f,0,0x464c457f);f[4]=2;f[5]=1;f[6]=1;put(f,16,2,2);put(f,18,183,2);put(f,20,1);put(f,24,0x100,8);put(f,32,64,8);put(f,52,64,2);put(f,54,56,2);put(f,56,count,2);
 for(unsigned i=0;i<count;++i){size_t p=64+56*i;auto addr=0x100+4*(count-1-i);put(f,p,1);put(f,p+4,addr==0x100?5:6);put(f,p+8,data,8);put(f,p+16,addr,8);put(f,p+32,addr==0x100?4:0,8);put(f,p+40,4,8);}
 put(f,data,0xd2800540);Core c;std::string error;assert(loadElf(f,c,error)&&c.regions.size()==count+1);assert(c.tick()&&c.read(0)==42);assert(c.memory[0x104]==0);
 auto unchanged=[&]{assert(c.pc==0x104&&c.read(0)==42&&c.regions.size()==count+1&&c.memory[0x100]==0x40);};
 put(f,64+16,0x100,8);assert(!loadElf(f,c,error));unchanged();put(f,64+16,0x100+4*(count-1),8);
 put(f,64+48,3,8);assert(!loadElf(f,c,error));unchanged();put(f,64+48,4096,8);assert(!loadElf(f,c,error));unchanged();put(f,64+48,0,8);
 put(f,64+4,0);assert(!loadElf(f,c,error));unchanged();put(f,64+4,6);
 put(f,64+40,UINT64_MAX,8);assert(!loadElf(f,c,error));unchanged();put(f,64+40,4,8);
 auto nro=kodama::diagnosticNro();put(nro,0x34,UINT32_MAX);assert(!loadNro(nro,c,error));unchanged();
 std::vector<uint8_t> nso(0x100);put(nso,0,0x304f534e);put(nso,0x10,0x100);put(nso,0x18,4);put(nso,0x60,UINT32_MAX);assert(!loadNso(nso,c,error));unchanged();
 // Independent byte map validates adjacency, overlap, and sorted insertion.
 Core q;std::array<bool,4096> occupied{};std::mt19937 rng(42);
 for(unsigned n=0;n<20000;n++){unsigned start=rng()%4096,len=rng()%32;bool ok=len&&start+len<=4096;
  if(ok)for(unsigned j=start;j<start+len;++j)if(occupied[j])ok=false;
  // Ignore out-of-test-window requests (guest memory itself is larger).
  if(start+len>4096)continue;
  assert(q.mapRegion(start,len,Core::Read)==ok);if(ok)for(unsigned j=start;j<start+len;++j)occupied[j]=true;
 }
 for(unsigned i=0;i<4096;++i)assert(q.canAccess(i,1,Core::Read)==occupied[i]);
}
