#include "app/src/main/cpp/file_boot.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
static uint32_t req(Core& c,uint32_t h,uint32_t cmd,uint64_t ptr=0,uint64_t n=0){
 auto a=0x3000;std::fill(c.memory.begin()+a,c.memory.begin()+a+4096,0);
 assert(c.store(a,4,4)&&c.store(a+4,(cmd==2||cmd==3)?10:8,4)&&c.store(a+16,0x49434653,4)&&c.store(a+24,cmd,4)&&c.store(a+32,ptr,8)&&c.store(a+40,n,8));
 return c.sendUserRequest(a,4096,h);
}
int main(){using namespace kodama;
 Core c;assert(c.mapRegion(0x3000,8192,3));assert(c.mapRegion(0x5000,4096,1));
 auto h=c.openSession(Core::Service::KodamaSave),other=c.openSession(Core::Service::KodamaSave);
 assert(req(c,h,0)!=0);assert(c.save.initialize({1,2,3}));assert(!req(c,h,0)&&req(c,other,0)!=0);
 assert(req(c,h,2,0x5000,3)!=0&&req(c,h,2,0x4000,2)!=0&&req(c,h,3,0x3000,4)!=0);
 assert(!req(c,h,2,0x4000,3)&&c.memory[0x4002]==3);
 c.memory[0x4000]=9;assert(!req(c,h,3,0x4000,3)&&!c.save.dirty);assert(!req(c,h,5)&&req(c,h,4)!=0);
 assert(!req(c,h,3,0x4000,3)&&!req(c,h,4)&&c.save.dirty&&c.save.committed[0]==9);
 c.memory[0x4000]=8;assert(!req(c,h,3,0x4000,3)&&!c.closeHandle(h)&&!c.save.stagedValid&&c.save.committed[0]==9);
 assert(!req(c,other,0)&&req(c,other,4)!=0);
 std::ifstream in("samples/kodama_save_test.nro",std::ios::binary);std::vector<uint8_t> f{std::istreambuf_iterator<char>(in),{}}, seed,updated;
 assert(!f.empty());auto r=runFileBoot(f,fileBootBudget,&seed,&updated);
 if(r.state!=BootResult::Exited||r.x0!=1) {fprintf(stderr,"%s\n",formatBootReport(r).c_str());return 1;}
 assert(updated.size()==8&&updated[0]==1);seed=updated;
 r=runFileBoot(f,fileBootBudget,&seed,&updated);assert(r.state==BootResult::Exited&&r.x0==2&&updated[0]==2);
 r=runFileBoot(f,unsigned(r.steps-1),&seed,&updated);assert(r.state==BootResult::Limit&&updated.empty());
 for(size_t p=0x80;p+4<=0x1000;p+=4)if(f[p]==0xe1&&f[p+1]==0&&f[p+2]==0&&f[p+3]==0xd4){f[p]=f[p+1]=f[p+2]=f[p+3]=255;break;}
 r=runFileBoot(f,fileBootBudget,&seed,&updated);assert(r.state==BootResult::Fault&&updated.empty());
}
