#include "app/src/main/cpp/file_boot.hpp"
#include <fstream>
#include <iterator>
#include <cassert>
#include <limits>
static constexpr uint64_t msg=0x3000,buf=0x4000;
static uint32_t call(Core& c,uint32_t h,unsigned cmd,unsigned words=8,uint64_t ptr=0,uint64_t n=0,uint64_t off=0){
 std::fill(c.memory.begin()+msg,c.memory.begin()+msg+4096,0);
 assert(c.store(msg,4,4)&&c.store(msg+4,words,4)&&c.store(msg+16,0x49434653,4)&&c.store(msg+24,cmd,4));
 assert(c.store(msg+32,ptr,8)&&c.store(msg+40,n,8)&&c.store(msg+48,off,8));
 return c.sendUserRequest(msg,4096,h);
}
static uint64_t result(Core& c){uint64_t n=0;assert(c.load(msg+32,n,8));return n;}
int main(){Core c;assert(c.mapRegion(msg,8192,3));assert(c.mapRegion(0x5000,4096,1));
 auto h=c.openSession(Core::Service::KodamaSave),other=c.openSession(Core::Service::KodamaSave);
 assert(c.save.initialize({1,2,3,4,5}));assert(!call(c,h,0));
 assert(!call(c,h,6,12,buf,3,3)&&result(c)==2&&c.memory[buf]==4&&c.memory[buf+1]==5);
 assert(!call(c,h,6,12,buf,3,5)&&result(c)==0);
 assert(call(c,h,6,12,buf,3,6));assert(call(c,h,6,12,0x5000,1,0));
 c.memory[buf]=9;c.memory[buf+1]=8;
 assert(!call(c,h,7,12,buf,2,1)&&result(c)==2);
 assert(c.save.committed==std::vector<uint8_t>({1,2,3,4,5}));
 assert(!call(c,h,6,12,buf,5,0)&&result(c)==5&&c.memory[buf+1]==9&&c.memory[buf+2]==8);
 assert(!call(c,h,7,12,buf,1,8));assert(!call(c,h,9)&&result(c)==9);
 assert(c.save.view()==std::vector<uint8_t>({1,9,8,4,5,0,0,0,1}));
 auto before=c.save.view();
 assert(call(c,h,7,12,buf,2,GuestSave::maxBytes-1));
 assert(call(c,h,7,12,buf,1,std::numeric_limits<uint64_t>::max()));
 assert(call(c,h,7,10,buf,1,0));assert(call(c,h,7,12,msg,1,0));assert(call(c,other,7,12,buf,1,0));
 assert(call(c,h,8,10,0));assert(call(c,h,8,10,GuestSave::maxBytes+1));assert(c.save.view()==before);
 assert(!call(c,h,8,10,3));assert(!call(c,h,8,10,6));assert(c.save.view()==std::vector<uint8_t>({1,9,8,0,0,0}));
 assert(!call(c,h,5));assert(c.save.view()==c.save.committed&&!c.save.dirty);
 assert(!call(c,h,7,12,buf,1,GuestSave::maxBytes-1));assert(!call(c,h,9)&&result(c)==GuestSave::maxBytes);
 assert(!call(c,h,8,10,4));assert(!call(c,h,4));assert(c.save.dirty&&c.save.committed==std::vector<uint8_t>({1,2,3,4}));
 assert(!call(c,h,7,12,buf,1,0));assert(!c.closeHandle(h)&&!c.save.stagedValid);
 assert(!call(c,other,0)&&!call(c,other,9)&&result(c)==4);
 // Execute real guest instructions through the loader and private IPC ABI.
 std::ifstream in("samples/kodama_save_range_test.nro",std::ios::binary);
 std::vector<uint8_t> f{std::istreambuf_iterator<char>(in),{}},seed,updated;
 assert(!f.empty());auto r=kodama::runFileBoot(f,kodama::fileBootBudget,&seed,&updated);
 assert(r.state==kodama::BootResult::Exited&&r.x0==1&&updated.size()==16&&updated[8]==1);
 seed=updated;seed[0]=0x77; // untouched data must survive a partial update
 r=kodama::runFileBoot(f,kodama::fileBootBudget,&seed,&updated);
 assert(r.state==kodama::BootResult::Exited&&r.x0==2&&updated[0]==0x77&&updated[8]==2);
 r=kodama::runFileBoot(f,unsigned(r.steps-1),&seed,&updated);
 assert(r.state==kodama::BootResult::Limit&&updated.empty());
}
