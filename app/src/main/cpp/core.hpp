#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <cmath>
#include <cfenv>
#include <cstring>
#include <limits>
#include <type_traits>
#include "guest_pcm.hpp"
#include "guest_audio_out.hpp"
#include "guest_network.hpp"
#include "guest_save.hpp"
struct Core {
 std::array<uint64_t,32> x{};
 using Vector = std::array<uint8_t,16>;
 using VectorFile = std::array<Vector,32>;
 VectorFile simd{};
 uint32_t fpsr=0;
 static constexpr uint64_t defaultMemory=65536, maxMemory=16*1024*1024, stackSize=4096;
 enum Permission : unsigned { Read=1, Write=2, Execute=4 };
 struct Region {uint64_t begin,end; unsigned perms;};
 static size_t checkedSize(uint64_t size){if(size<defaultMemory||size>maxMemory||(size&4095))throw std::invalid_argument("Invalid guest memory size");return static_cast<size_t>(size);}
 std::vector<uint8_t> memory;
 std::vector<Region> regions;
 bool mapped=false;
 static constexpr uint64_t heapGranule=2*1024*1024;
 uint64_t heapBase=0,heapSize=0;
 // Cooperative single-core test scheduler. No host threads or wall-clock waits.
 enum class ThreadState { Free, Created, Runnable, Waiting, Exited };
 struct Thread {
  ThreadState state=ThreadState::Free;
  std::array<uint64_t,32> regs{};
  VectorFile simd{};
  uint32_t fpsr=0;
  uint64_t pc=0,sp=0,stackTop=0,id=0,tpidr=0;
  uint32_t handle=0,priority=0;
  bool n=false,z=false,c=false,v=false;
  std::array<uint64_t,64> waitIds{};
  size_t waitCount=0;
 };
 std::array<Thread,16> threads{};
 size_t currentThread=0;
 // Experimental TLR pool: one reserved slot followed by 16 thread slots.
 static constexpr uint64_t tlrSize=0x200, ipcSize=0x100, tlrPoolSize=0x3000;
 uint64_t tlrBase=0;
 uint64_t threadLocalAddress(size_t slot) const {return tlrBase?tlrBase+(slot+1)*tlrSize:0;}
 bool enableThreadLocal(){
  if(tlrBase)return true;
  if(!mapped||heapSize||currentThread!=0||std::any_of(threads.begin()+1,threads.end(),[](const Thread& t){return t.state!=ThreadState::Free;}))return false;
  const uint64_t base=memory.size()-stackSize-tlrPoolSize;
  if(!mapRegion(base,tlrPoolSize,Read|Write))return false;
  std::fill(memory.begin()+base,memory.begin()+base+tlrPoolSize,0);tlrBase=base;return true;
 }
 void clearThreadLocal(size_t slot){if(tlrBase){auto a=threadLocalAddress(slot);std::fill(memory.begin()+a,memory.begin()+a+tlrSize,0);}}

 bool stalled=false; // no runnable thread, but at least one blocked waiter
 static bool live(ThreadState s){return s==ThreadState::Created||s==ThreadState::Runnable||s==ThreadState::Waiting;}
 uint32_t nextThreadHandle=0x100;
 static constexpr uint32_t currentThreadHandle=0xffff8000u;

 explicit Core(uint64_t size=defaultMemory):memory(checkedSize(size),0),sp(size){threads[0].state=ThreadState::Runnable;threads[0].id=1;threads[0].stackTop=size;threads[0].priority=44;}
 bool mapRegion(uint64_t addr,uint64_t len,unsigned perms){
  if(!len||!perms||(perms&~7u)||addr>memory.size()||len>memory.size()-addr)return false;
  // Only adjacent regions can overlap a new range in the sorted map.
  auto it=std::lower_bound(regions.begin(),regions.end(),addr,
   [](const Region& r,uint64_t a){return r.begin<a;});
  if(it!=regions.end()&&it->begin<addr+len)return false;
  if(it!=regions.begin()&&(it-1)->end>addr)return false;
  regions.insert(it,{addr,addr+len,perms});
  mapped=true;return true;
 }
 bool canAccess(uint64_t addr,uint64_t len,unsigned perm) const {
  if(!len||addr>memory.size()||len>memory.size()-addr)return false;
  if(!mapped)return true;
  uint64_t end=addr+len;
  // Region insertion and heap updates maintain sorted, nonoverlapping ranges.
  // Skip all earlier regions, then validate every region touched by the access.
  auto it=std::upper_bound(regions.begin(),regions.end(),addr,
   [](uint64_t a,const Region& r){return a<r.end;});
  for(;it!=regions.end();++it){const auto& r=*it;if(r.begin>addr||(r.perms&perm)!=perm)return false;addr=std::min(end,r.end);if(addr==end)return true;}
  return false;
 }
 bool mapStack(){return mapRegion(memory.size()-stackSize,stackSize,Read|Write);}
 // Restricted single-process Horizon heap model. The backing store never grows.
 uint32_t setHeapSize(uint64_t requested){
  if(requested%heapGranule || requested>0x100000000ULL)return 0xca01;
  if(!mapped)return 0xd401;
  uint64_t limit=tlrBase?tlrBase:memory.size()-stackSize,base=heapBase;
  if(!base){
   uint64_t end=0;
   for(const auto& r:regions)if(r.begin<limit)end=std::max(end,r.end);
   base=std::max(heapGranule,(end+heapGranule-1)&~(heapGranule-1));
  }
  if(base>limit||requested>limit-base)return 0xd001;
  // A live synthetic thread stack must not be unmapped by shrinking the heap.
  if(requested<heapSize)for(const auto& t:threads)
   if(live(t.state)&&t.stackTop&&
      t.stackTop-stackSize<base+heapSize&&base+requested<t.stackTop)return 0xd401;
  auto isHeap=[&](const Region& r){return heapSize&&r.begin==heapBase&&r.end==heapBase+heapSize;};
  for(const auto& r:regions)if(!isHeap(r)&&requested&&base<r.end&&r.begin<base+requested)return 0xd401;
  // Allocate metadata before modifying the existing map or backing memory.
  auto updated=regions;
  updated.erase(std::remove_if(updated.begin(),updated.end(),isHeap),updated.end());
  if(requested)updated.push_back({base,base+requested,Read|Write});
  std::sort(updated.begin(),updated.end(),[](const Region& a,const Region& b){return a.begin<b.begin;});
  std::fill(memory.begin()+base+std::min(heapSize,requested),memory.begin()+base+std::max(heapSize,requested),0);
  regions.swap(updated);heapBase=base;heapSize=requested;return 0;
 }
 // Minimal QueryMemory model for page-aligned test regions only. Regions
 // smaller than a page are not promoted to full pages with false permissions.
 uint32_t queryMemory(uint64_t output,uint64_t addr){
  constexpr uint64_t infoSize=0x28;
  if(!mapped||addr>=memory.size())return 0xd401;
  if(!canAccess(output,infoSize,Write))return 0xd401;
  uint64_t begin=0,end=memory.size();unsigned perms=0,type=0;
  for(const auto& r:regions){
   if(r.end<=addr){begin=r.end;continue;}
   if(r.begin>addr){end=r.begin;break;}
   begin=r.begin;end=r.end;perms=r.perms;
   if(heapSize&&begin==heapBase&&end==heapBase+heapSize)type=5; // Normal
   else if(begin==memory.size()-stackSize&&end==memory.size())type=11; // Stack
   else type=(perms&Write)?4:3; // simplified CodeData / Code
   break;
  }
  if((begin|end)&4095)return 0xd401;
  // Validate the whole destination before writing any bytes.
  store(output,begin,8);store(output+8,end-begin,8);
  store(output+16,type,4);store(output+20,0,4);store(output+24,perms,4);
  store(output+28,0,4);store(output+32,0,4);store(output+36,0,4);
  return 0;
 }
 // Single-core exclusive monitor. A context switch or kernel entry may
 // conservatively clear it; no host atomics or parallel guest execution.
 uint64_t exclusiveAddress=0;
 unsigned exclusiveSize=0;
 void clearExclusive(){exclusiveSize=0;}
 uint64_t pc=0;
 bool halted=false;
 bool nf=false,zf=false,cf=false,vf=false;
 bool horizonTestMode=false;
 uint64_t sp=65536;
 bool store(uint64_t a,uint64_t v,unsigned size){if(size>8||!canAccess(a,size,Write))return false;if(exclusiveSize&&a<exclusiveAddress+exclusiveSize&&exclusiveAddress<a+size)clearExclusive();for(unsigned i=0;i<size;i++)memory[a+i]=uint8_t(v>>(8*i));return true;}
 bool load(uint64_t a,uint64_t &v,unsigned size) const {if(size>8||!canAccess(a,size,Read))return false;v=0;for(unsigned i=0;i<size;i++)v|=uint64_t(memory[a+i])<<(8*i);return true;}
 // Diagnostic stop information, not architectural exception delivery.
 enum class StopReason { None, Halted, Stalled, MisalignedFetch, FetchDenied, Breakpoint, ServiceRejected, InstructionRejected };
 struct StopInfo {StopReason reason=StopReason::None;uint64_t address=0;uint32_t instruction=0;bool hasInstruction=false;};
 StopInfo lastStop{};
 bool tick(){
  lastStop={};
  auto stop=[&](StopReason reason,uint32_t instruction=0,bool fetched=false){lastStop={reason,pc,instruction,fetched};return false;};
  if(halted)return stop(StopReason::Halted);
  if(stalled)return stop(StopReason::Stalled);
  if(pc&3)return stop(StopReason::MisalignedFetch);
  if(!canAccess(pc,4,Execute))return stop(StopReason::FetchDenied);
  uint32_t w=0;for(unsigned i=0;i<4;i++)w|=uint32_t(memory[pc+i])<<(8*i);
  if((w&0xffe0001fu)==0xd4200000u)return stop(StopReason::Breakpoint,w,true);
  const auto old=pc;pc+=4;
  if(!step(w)){pc=old;return stop((w&0xffe0001fu)==0xd4000001u?StopReason::ServiceRejected:StopReason::InstructionRejected,w,true);}
  return true;
 }
 uint64_t read(unsigned r) const { return r==31?0:x[r]; }
 void write(unsigned r,uint64_t v){if(r!=31)x[r]=v;}
 bool condition(unsigned c) const {
  bool result=false;
  switch(c>>1){case 0:result=zf;break;case 1:result=cf;break;case 2:result=nf;break;case 3:result=vf;break;case 4:result=cf&&!zf;break;case 5:result=nf==vf;break;case 6:result=!zf&&nf==vf;break;case 7:return true;}
  return (c&1)?!result:result;
 }
 // Handles are never recycled, even when their fixed storage slots are reused.
 Thread* findThread(uint32_t handle){
  if(handle==currentThreadHandle)return &threads[currentThread];
  if(!handle)return nullptr;
  for(auto& t:threads)if(t.state!=ThreadState::Free&&t.handle==handle)return &t;
  return nullptr;
 }
 uint32_t createThread(uint64_t entry,uint64_t arg,uint64_t top,uint32_t priority,uint32_t cpu,uint32_t& handle){
  if(!mapped||(entry&3)||!canAccess(entry,4,Execute)||(top&4095)||top<stackSize||
     !canAccess(top-stackSize,stackSize,Read|Write)||(tlrBase&&top-stackSize<tlrBase+tlrPoolSize&&tlrBase<top)||priority>63||!(cpu<=3||cpu==0xfffffffeu))return 0xd401;
  for(const auto& t:threads)if(live(t.state)&&
      t.stackTop==top)return 0xd401;
  if(nextThreadHandle>=0x7fffffffu)return 0xd001;
  for(size_t i=1;i<threads.size();++i)if(threads[i].state==ThreadState::Free){
   Thread t;t.state=ThreadState::Created;t.pc=entry;t.sp=t.stackTop=top;t.regs[0]=arg;
   t.handle=nextThreadHandle++;t.id=uint64_t(t.handle)+1;t.priority=priority;
   clearThreadLocal(i);handle=t.handle;threads[i]=t;return 0;
  }
  return 0xd001;
 }
 uint32_t startThread(uint32_t handle){
  auto t=findThread(handle);if(!t||t->state!=ThreadState::Created)return 0xd401;
  t->state=ThreadState::Runnable;return 0;
 }
 uint32_t closeThread(uint32_t handle){
  if(handle==currentThreadHandle)return 0xd401;
  auto t=findThread(handle);if(!t)return 0xd401;
  t->handle=0;
  if(t->state==ThreadState::Exited||t->state==ThreadState::Created){clearThreadLocal(size_t(t-threads.data()));*t=Thread{};}
  return 0;
 }
 // Manual-reset events in the cooperative diagnostic scheduler. Handles share
 // the monotonically allocated thread range; event wait IDs are type-tagged.
 struct Event {uint32_t writable=0,readable=0;uint64_t id=0;bool signaled=false;};
 std::array<Event,16> events{};
 Event* findEvent(uint32_t h){
  if(!h)return nullptr;
  for(auto& e:events)if(e.writable==h||e.readable==h)return &e;
  return nullptr;
 }
 uint32_t createEvent(uint32_t& w,uint32_t& r){
  if(nextThreadHandle>0x7ffffffdu)return 0xd001;
  for(auto& e:events)if(!e.id){
   w=nextThreadHandle++;r=nextThreadHandle++;
   e={w,r,(1ULL<<63)|r,false};return 0;
  }
  return 0xd001;
 }
 uint32_t closeEvent(uint32_t h){
  auto e=findEvent(h);if(!e)return 0xe401;
  if(e->writable==h)e->writable=0;else e->readable=0;
  // Pending wait IDs never alias another object, even after slot reuse.
  // With both ends closed, a pending wait can only be canceled in this model.
  if(!e->writable&&!e->readable)*e=Event{};
  return 0;
 }
 uint32_t signalEvent(uint32_t h){
  auto e=findEvent(h);if(!e||e->writable!=h)return 0xe401;
  e->signaled=true;notifyReady(e->id);return 0;
 }
 uint32_t clearEvent(uint32_t h,bool reset){
  auto e=findEvent(h);if(!e||(reset&&e->readable!=h))return 0xe401;
  if(reset&&!e->signaled)return 0xfa01;
  e->signaled=false;return 0;
 }
 // Wait references are stable object IDs, not reusable slots or guest memory.
 void completeWait(Thread& t,uint32_t result,size_t index=0){
  t.regs[0]=result;if(!result)t.regs[1]=index;
  t.waitCount=0;t.waitIds.fill(0);t.state=ThreadState::Runnable;
 }
 void notifyReady(uint64_t id){
  for(auto& t:threads)if(t.state==ThreadState::Waiting){
   for(size_t i=0;i<t.waitCount;++i)if(t.waitIds[i]==id){completeWait(t,0,i);break;}
  }
 }
 bool waitSynchronization(){
  const uint64_t addr=read(1),timeout=read(3);
  const uint32_t count=uint32_t(read(2));
  if(count>64){write(0,0xee01);return true;}
  if(count&&!canAccess(addr,uint64_t(count)*4,Read)){write(0,0xe601);return true;}
  std::array<uint64_t,64> ids{};size_t ready=count;
  for(size_t i=0;i<count;++i){
   uint64_t h=0;load(addr+i*4,h,4);
   auto t=h==currentThreadHandle?nullptr:findThread(uint32_t(h));
   bool signaled=false;
   if(t){ids[i]=t->id;signaled=t->state==ThreadState::Exited;}
   else if(auto e=findEvent(uint32_t(h));e&&e->readable==h){ids[i]=e->id;signaled=e->signaled;}
   else {write(0,0xe401);return true;}
   if(signaled&&ready==count)ready=i;
  }
  if(ready!=count){write(0,0);write(1,ready);return true;}
  if(!timeout){write(0,0xea01);return true;}
  // No virtual clock yet. Reject finite blocking waits without changing state.
  if(timeout!=UINT64_MAX)return false;
  auto& t=threads[currentThread];t.waitIds=ids;t.waitCount=count;
  t.state=ThreadState::Waiting;schedule(false);return true;
 }
 uint32_t cancelWait(uint32_t h){
  auto t=findThread(h);if(!t||h==currentThreadHandle)return 0xe401;
  // Restricted model: only currently blocked calls can be interrupted.
  if(t->state!=ThreadState::Waiting)return 0xd401;
  completeWait(*t,0xec01);return 0;
 }
 void schedule(bool exiting){
  clearExclusive();
  auto& old=threads[currentThread];
  if(exiting){old.state=ThreadState::Exited;notifyReady(old.id);if(!old.handle){clearThreadLocal(currentThread);old=Thread{};}}
  else {old.regs=x;old.simd=simd;old.fpsr=fpsr;old.pc=pc;old.sp=sp;old.n=nf;old.z=zf;old.c=cf;old.v=vf;}
  for(size_t offset=1;offset<=threads.size();++offset){
   size_t i=(currentThread+offset)%threads.size();auto& t=threads[i];
   if(t.state!=ThreadState::Runnable)continue;
   stalled=false;currentThread=i;x=t.regs;simd=t.simd;fpsr=t.fpsr;pc=t.pc;sp=t.sp;nf=t.n;zf=t.z;cf=t.c;vf=t.v;return;
  }
  stalled=std::any_of(threads.begin(),threads.end(),[](const Thread& t){return t.state==ThreadState::Waiting;});
  halted=!stalled;
 }
 // Restricted user-buffer HIPC/CMIF transport. Sessions are local test objects.
 enum class Service { None, Manager, Settings, JoyMic, JoyAudioOut, JoyNet, KodamaSave };
 GuestSave save;
 uint32_t saveOwner=0;
 static constexpr uint64_t saveServiceName=0x657661733a646bULL; // kd:save
 // JoyVale-private test service, not the Horizon audin ABI.
 GuestPcm mic;
 uint32_t micOwner=0;
 bool micHostEnabled=false;
 void enableHostMic(bool enabled){micHostEnabled=enabled;if(!enabled){mic.clear();micOwner=0;}}
 size_t feedMic(const int16_t* samples,size_t n){if(!micHostEnabled||!micOwner||!samples||n>GuestPcm::capacity)return 0;mic.push(samples,n);return n;}
 // Private stereo playback service; not Horizon audout.
 GuestAudioOut audioOut;
 uint32_t audioOwner=0;
 bool audioHostEnabled=false;
 void enableHostAudio(bool enabled){audioHostEnabled=enabled;if(!enabled){audioOut.clear();audioOwner=0;}}
 size_t drainAudio(int16_t* out,size_t frames){if(!audioHostEnabled||!audioOwner||!out||frames>GuestAudioOut::capacity)return 0;return audioOut.drain(out,frames);}
 GuestNetwork netIn,netOut;
 uint32_t netOwner=0;
 bool netHostEnabled=false;
 void resetNet(){netIn.clear();netOut.clear();netOwner=0;}
 void enableHostNet(bool enabled){netHostEnabled=enabled;if(!enabled)resetNet();}
 bool feedNet(uint32_t sender,const uint8_t* data,size_t n){return netHostEnabled&&netOwner&&sender&&netIn.push(sender,data,n);}
 bool drainNet(GuestNetwork::Packet& p){if(!netHostEnabled||!netOwner||!netOut.count)return false;p=*netOut.peek();netOut.pop();return true;}
 struct Session { Service service=Service::None; uint32_t handle=0; bool initialized=false; };
 std::array<Session,16> sessions{};
 uint32_t nextSessionHandle=0x80000000u;
 Session* findSession(uint32_t h){for(auto& s:sessions)if(s.service!=Service::None&&s.handle==h)return &s;return nullptr;}
 uint32_t openSession(Service service){
  if(nextSessionHandle>=0xf0000000u)return 0;
  for(auto& s:sessions)if(s.service==Service::None){s={service,nextSessionHandle++,false};return s.handle;}
  return 0;
 }
 uint32_t closeHandle(uint32_t h){if(auto s=findSession(h)){if(micOwner==h){mic.clear();micOwner=0;}if(audioOwner==h){audioOut.clear();audioOwner=0;}if(netOwner==h)resetNet();if(saveOwner==h){save.discard();saveOwner=0;}*s=Session{};return 0;}if(findEvent(h))return closeEvent(h);return closeThread(h);}
 uint32_t connectPort(uint64_t addr,uint32_t& handle){
  if(!mapped)return 0xd401;
  const std::array<uint8_t,4> name={'s','m',':',0};
  if(!canAccess(addr,name.size(),Read))return 0xe601;
  if(!std::equal(name.begin(),name.end(),memory.begin()+addr))return 0xf201;
  handle=openSession(Service::Manager);return handle?0:0xd001;
 }
 uint32_t sendUserRequest(uint64_t addr,uint64_t size,uint32_t handle){
  if(addr&4095)return 0xcc01;
  if(size!=4096)return 0xca01; // only one page supported in this test model
  return sendRequest(addr,size,handle,false);
 }
 uint32_t sendTlsRequest(uint32_t handle){
  if(!tlrBase)return 0xd401;
  return sendRequest(threadLocalAddress(currentThread),ipcSize,handle,true);
 }
 uint32_t sendRequest(uint64_t addr,uint64_t size,uint32_t handle,bool tls){
  auto session=findSession(handle);if(!session)return 0xe401;
  if(!mapped||!canAccess(addr,size,Read|Write))return 0xe601;
  if(tls&&session->service!=Service::Manager&&session->service!=Service::Settings)return 0xd401;
  auto get=[&](unsigned off,unsigned bytes=4){uint64_t value=0;load(addr+off,value,bytes);return value;};
  const auto h0=get(0),h1=get(4);
  // No descriptor arrays, domains, received statics, or incoming handles.
  if(h0!=4||(h1&~0x800003ffULL))return 0xd401;
  bool pid=bool(h1&0x80000000u);
  if(pid&&get(8)!=1)return 0xd401;
  unsigned raw=pid?20:8, start=(raw+15)&~15u, words=h1&1023u, end=raw+4*words;
  if(end>size||end<start+16||get(start)!=0x49434653u||get(start+4)!=0||get(start+12)!=0)return 0xd401;
  unsigned cmd=get(start+8);unsigned payload=0;uint64_t value=0;uint32_t moved=0;
  // Return explicit failure for unsupported commands, never pretend they ran.
  if(session->service==Service::Manager){
   if(cmd==0&&pid&&words==10&&get(start+16,8)==0){session->initialized=true;}
   else if(cmd==1&&!pid&&words==10&&session->initialized&&(get(start+16,8)==0x746573ULL||get(start+16,8)==0x63696d3a766aULL||get(start+16,8)==0x74756f3a766aULL||get(start+16,8)==0x74656e3a766aULL||get(start+16,8)==saveServiceName)){
    moved=openSession(get(start+16,8)==0x746573ULL?Service::Settings:get(start+16,8)==0x63696d3a766aULL?Service::JoyMic:get(start+16,8)==0x74756f3a766aULL?Service::JoyAudioOut:get(start+16,8)==saveServiceName?Service::KodamaSave:Service::JoyNet);if(!moved)return 0xd001;
   }else return 0xd401;
  }else if(session->service==Service::Settings&&!pid&&words==8){
   if(cmd==0){payload=8;value=0x53552d6e65ULL;} // en-US
   else return 0xd401;
  }else if(session->service==Service::JoyMic&&!pid){
   if(cmd==0&&words==8){ // start, requires explicit host opt-in
    if(!micHostEnabled||micOwner)return 0xd401;
    mic.clear();micOwner=handle;
   }else if(cmd==1&&words==10){ // read PCM16 into a separate guest buffer
    if(!micHostEnabled||micOwner!=handle)return 0xd401;
    uint64_t out=get(start+16,8),count=get(start+24,8);
    if(!count||count>GuestPcm::maxRead||(out&1)||!canAccess(out,count*2,Write)||
       (out<addr+size&&addr<out+count*2))return 0xe601;
    value=std::min<uint64_t>(count,mic.count);payload=8;
    for(uint64_t i=0;i<count;++i)store(out+i*2,uint16_t(mic.pop()),2);
   }else if(cmd==2&&words==8){ // stop and erase queued samples
    if(micOwner!=handle)return 0xd401;
    mic.clear();micOwner=0;
   }else return 0xd401;
  }else if(session->service==Service::JoyAudioOut&&!pid){
   if(cmd==0&&words==8){
    if(!audioHostEnabled||audioOwner)return 0xd401;
    audioOut.clear();audioOwner=handle;
   }else if(cmd==1&&words==10){
    if(!audioHostEnabled||audioOwner!=handle)return 0xd401;
    uint64_t src=get(start+16,8),frames=get(start+24,8);
    if(!frames||frames>GuestAudioOut::maxWrite||(src&1)||!canAccess(src,frames*4,Read)||
       (src<addr+size&&addr<src+frames*4))return 0xe601;
    if(frames>GuestAudioOut::capacity-audioOut.count)return 0xd001;
    for(uint64_t i=0;i<frames;++i){uint64_t l=0,r=0;load(src+4*i,l,2);load(src+4*i+2,r,2);
     auto pcm=[](uint64_t v){return static_cast<int16_t>(v<32768?int32_t(v):int32_t(v)-65536);};
     audioOut.push(pcm(l),pcm(r));}
    payload=8;value=frames;
   }else if(cmd==2&&words==8){
    if(audioOwner!=handle)return 0xd401;
    audioOut.clear();audioOwner=0;
   }else return 0xd401;
  }else if(session->service==Service::JoyNet&&!pid){
   if(cmd==0&&words==8){if(!netHostEnabled||netOwner)return 0xd401;resetNet();netOwner=handle;}
   else if((cmd==1||cmd==2)&&words==10){
    if(!netHostEnabled||netOwner!=handle)return 0xd401;
    uint64_t ptr=get(start+16,8),n=get(start+24,8);
    if(!n||n>GuestNetwork::maxPayload||!canAccess(ptr,n,cmd==1?Read:Write)||(ptr<addr+size&&addr<ptr+n))return 0xe601;
    if(cmd==1){if(!netOut.push(0,memory.data()+ptr,size_t(n)))return 0xd001;value=n;payload=8;}
    else{const auto* packet=netIn.peek();payload=8;if(packet){if(packet->size>n)return 0xd001;std::copy_n(packet->data.begin(),packet->size,memory.begin()+ptr);value=(uint64_t(packet->sender)<<32)|packet->size;netIn.pop();}}
   }else if(cmd==3&&words==8){if(netOwner!=handle)return 0xd401;resetNet();}
   else return 0xd401;
  }else if(session->service==Service::KodamaSave&&!pid){
   if(!save.enabled)return 0xd401;
   if(cmd==0&&words==8){if(saveOwner)return 0xd401;saveOwner=handle;}
   else if(saveOwner!=handle)return 0xd401;
   else if(cmd==1&&words==8){payload=8;value=save.committed.size();}
   else if((cmd==2||cmd==3)&&words==10){
    uint64_t ptr=get(start+16,8),n=get(start+24,8);
    if(!n||n>GuestSave::maxBytes||!canAccess(ptr,n,cmd==2?Write:Read)||(ptr<addr+size&&addr<ptr+n))return 0xe601;
    if(cmd==2){if(n<save.committed.size())return 0xd001;std::copy(save.committed.begin(),save.committed.end(),memory.begin()+ptr);value=save.committed.size();payload=8;}
    else if(!save.stage(memory.data()+ptr,size_t(n)))return 0xd401;
   }else if(cmd==4&&words==8){if(!save.commit())return 0xd401;}
   else if(cmd==5&&words==8){save.discard();}
   else if((cmd==6||cmd==7)&&words==12){ // read/write at offset, transactional view
    uint64_t ptr=get(start+16,8),n=get(start+24,8),offset=get(start+32,8);
    if(!n||n>GuestSave::maxBytes||offset>GuestSave::maxBytes||!canAccess(ptr,n,cmd==6?Write:Read)||(ptr<addr+size&&addr<ptr+n))return 0xe601;
    if(cmd==6){const auto& data=save.view();if(offset>data.size())return 0xd001;
     value=std::min<uint64_t>(n,data.size()-offset);std::copy_n(data.begin()+offset,value,memory.begin()+ptr);payload=8;
    }else{if(!save.writeAt(size_t(offset),memory.data()+ptr,size_t(n)))return 0xd401;value=n;payload=8;}
   }else if(cmd==8&&words==10){uint64_t n=get(start+16,8);if(n>GuestSave::maxBytes||!save.resize(size_t(n)))return 0xd401;}
   else if(cmd==9&&words==8){payload=8;value=save.view().size();}
   else return 0xd401;
  }else return 0xd401;
  // The whole page was checked above; emit a bounded non-domain reply.
  std::fill(memory.begin()+addr,memory.begin()+addr+size,0);
  store(addr+4,8+payload/4+(moved?0x80000000u:0),4);
  if(moved){store(addr+8,1u<<5,4);store(addr+12,moved,4);}
  store(addr+16,0x4f434653u,4); // SFCO, version/result/token zero
  if(payload)store(addr+32,value,payload);
  return 0;
 }
 // Restricted IEEE binary32/binary64 model: default FPCR only, host rounding
 // forced to nearest-even; NaN results canonicalized (not ARM payload propagation).
 static constexpr uint32_t fpStatusMask=0x0800009fu;
 template<class F> static F lane(const Vector& v,unsigned offset=0){
  static_assert(std::numeric_limits<F>::is_iec559,"IEEE host required");
  using U=typename std::conditional<sizeof(F)==4,uint32_t,uint64_t>::type;
  U bits=0;for(unsigned i=0;i<sizeof(F);++i)bits|=U(v[offset+i])<<(8*i);
  F result;std::memcpy(&result,&bits,sizeof(F));return result;
 }
 template<class F> static void putLane(Vector& v,F value,unsigned offset=0){
  using U=typename std::conditional<sizeof(F)==4,uint32_t,uint64_t>::type;
  U bits=0;std::memcpy(&bits,&value,sizeof(F));
  for(unsigned i=0;i<sizeof(F);++i)v[offset+i]=uint8_t(bits>>(8*i));
 }
 struct ScopedFp {
  std::fenv_t saved{};bool valid=false;
  ScopedFp(){if(std::feholdexcept(&saved)==0){valid=true;if(std::fesetenv(FE_DFL_ENV)!=0||std::fesetround(FE_TONEAREST)!=0){std::fesetenv(&saved);valid=false;}}}
  ~ScopedFp(){if(valid)std::fesetenv(&saved);}
  ScopedFp(const ScopedFp&)=delete;ScopedFp& operator=(const ScopedFp&)=delete;
 };
 template<class F> static F fpArithmetic(F a,F b,unsigned op){
  volatile F av=a,bv=b,result;
  switch(op){case 0:result=av+bv;break;case 1:result=av-bv;break;case 2:result=av*bv;break;default:result=av/bv;break;}
  F r=result;return std::isnan(r)?std::numeric_limits<F>::quiet_NaN():r;
 }
 void accumulateFpFlags(){int f=std::fetestexcept(FE_ALL_EXCEPT);
  if(f&FE_INVALID)fpsr|=1;
  if(f&FE_DIVBYZERO)fpsr|=2;
  if(f&FE_OVERFLOW)fpsr|=4;
  if(f&FE_UNDERFLOW)fpsr|=8;
  if(f&FE_INEXACT)fpsr|=16;
 }
 template<class F> void compareFp(const Vector& a,const Vector& b,bool zero,bool signaling){
  F x=lane<F>(a),y=zero?F(0):lane<F>(b);
  if(std::isnan(x)||std::isnan(y)){nf=false;zf=false;cf=true;vf=true;
   // FCMP only signals for signaling NaNs; FCMPE signals for any NaN.
   using U=typename std::conditional<sizeof(F)==4,uint32_t,uint64_t>::type;
   auto snan=[](F value){U u=0;std::memcpy(&u,&value,sizeof(F));return std::isnan(value)&&!(u&(U(1)<<(sizeof(F)==4?22:51)));};
   if(signaling||snan(x)||snan(y))fpsr|=1;
  }else{nf=x<y;zf=x==y;cf=x>=y;vf=false;}
 }
 bool step(uint32_t w){
  unsigned d=w&31,n=(w>>5)&31;
  // NZCV user-accessible flag register. Only bits 31:28 are meaningful.
  if((w&0xffffffe0u)==0xd53b4200u){write(d,(uint64_t(nf)<<31)|(uint64_t(zf)<<30)|(uint64_t(cf)<<29)|(uint64_t(vf)<<28));return true;}
  if((w&0xffffffe0u)==0xd51b4200u){const auto v=read(d);nf=bool(v&(1ULL<<31));zf=bool(v&(1ULL<<30));cf=bool(v&(1ULL<<29));vf=bool(v&(1ULL<<28));return true;}
  // AArch64 user-accessible thread ID registers; no host register access.
  if((w&0xffffffe0u)==0xd53bd060u){if(!horizonTestMode||!tlrBase)return false;write(d,threadLocalAddress(currentThread));return true;}
  if((w&0xffffffe0u)==0xd53bd040u){if(!horizonTestMode||!tlrBase)return false;write(d,threads[currentThread].tpidr);return true;}
  if((w&0xffffffe0u)==0xd51bd040u){if(!horizonTestMode||!tlrBase)return false;threads[currentThread].tpidr=read(d);return true;}
  if((w&0xffe0001f)==0xd4000001){ // SVC subset in experimental Horizon mode
   if(!horizonTestMode)return false;
   unsigned id=(w>>5)&65535;
   // Preserve the monitor on rejected diagnostic service calls. Supported
   // kernel entries (including those returning an error code) invalidate it.
   const auto savedAddress=exclusiveAddress;const auto savedSize=exclusiveSize;
   auto reject=[&](){exclusiveAddress=savedAddress;exclusiveSize=savedSize;return false;};
   clearExclusive();
   if(id==6){auto result=queryMemory(read(0),read(2));write(0,result);if(!result)write(1,0);return true;}
   if(id==7){halted=true;return true;}
   if(id==8){uint32_t handle=0;auto result=createThread(read(1),read(2),read(3),uint32_t(read(4)),uint32_t(read(5)),handle);write(0,result);if(!result)write(1,handle);return true;}
   if(id==9){write(0,startThread(uint32_t(read(0))));return true;}
   if(id==10){schedule(true);return true;}
   if(id==11){auto ns=read(0);if(ns!=0&&ns!=UINT64_MAX&&ns!=UINT64_MAX-1)return reject();schedule(false);return true;}
   if(id==0x1f){uint32_t h=0;auto r=connectPort(read(1),h);write(0,r);if(!r)write(1,h);return true;}
   if(id==0x21){write(0,sendTlsRequest(uint32_t(read(0))));return true;}
   if(id==0x22){write(0,sendUserRequest(read(0),read(1),uint32_t(read(2))));return true;}
   if(id==0x45){uint32_t w=0,r=0;auto result=createEvent(w,r);write(0,result);if(!result){write(1,w);write(2,r);}return true;}
   if(id==0x11){write(0,signalEvent(uint32_t(read(0))));return true;}
   if(id==0x12||id==0x17){write(0,clearEvent(uint32_t(read(0)),id==0x17));return true;}
   if(id==0x18)return waitSynchronization()?true:reject();
   if(id==0x19){write(0,cancelWait(uint32_t(read(0))));return true;}
   if(id==0x16){write(0,closeHandle(uint32_t(read(0))));return true;}
   if(id==0x25||id==0x0c){auto t=findThread(uint32_t(read(1)));if(!t){write(0,0xd401);return true;}write(0,0);write(1,id==0x25?t->id:t->priority);return true;}

   if(id==1){auto result=setHeapSize(read(1));write(0,result);if(!result)write(1,heapBase);return true;}
   return reject();
  }
  if((w&0xfffff0ffu)==0xd503305fu){clearExclusive();return true;} // CLREX
  // Barriers are ordering no-ops in this strictly serial interpreter.
  if((w&0xfffff0ffu)==0xd50330bfu||(w&0xfffff0ffu)==0xd503309fu){
   unsigned option=(w>>8)&15;return (option&3)!=0;
  }
  if(w==0xd5033fdfu)return true; // ISB SY
  // Single-register load/store exclusive (optionally acquire/release).
  // Pair exclusives, LSE atomics and device memory remain unsupported.
  if((w&0x3fff7c00u)==0x085f7c00u || (w&0x3fe07c00u)==0x08007c00u){
   unsigned size=1u<<(w>>30),status=(w>>16)&31;
   uint64_t addr=n==31?sp:read(n),v=0;
   bool loading=bool(w&(1u<<22));
   if((addr&(size-1))||!canAccess(addr,size,loading?Read:Write))return false;
   if(loading){
    if(!load(addr,v,size))return false;
    write(d,v);exclusiveAddress=addr;exclusiveSize=size;
   }else{
    // Reject constrained-unpredictable register overlaps (WZR allowed).
    if(status!=31&&(status==d||status==n))return false;
    bool success=exclusiveSize==size&&exclusiveAddress==addr;
    clearExclusive();
    if(success&&!store(addr,read(d),size))return false;
    write(status,success?0:1);
   }
   return true;
  }
  // Non-exclusive acquire and release loads/stores (LDAR/STLR).
  if((w&0x3ffffc00u)==0x08dffc00u||(w&0x3ffffc00u)==0x089ffc00u){
   unsigned size=1u<<(w>>30);uint64_t addr=n==31?sp:read(n),v=0;
   if(addr&(size-1))return false;
   if(w&(1u<<22)){if(!load(addr,v,size))return false;write(d,v);return true;}
   return store(addr,read(d),size);
  }
  if((w&0x7f800000)==0x52800000 && ((w>>31)||((w>>21)&3)<2)){write(d,uint64_t((w>>5)&65535)<<(((w>>21)&3)*16));return true;}
  if((w&0x7f800000)==0x72800000 && ((w>>31)||((w>>21)&3)<2)){unsigned s=((w>>21)&3)*16;uint64_t v=(read(d)&~(uint64_t(65535)<<s))|(uint64_t((w>>5)&65535)<<s);write(d,(w>>31)?v:uint32_t(v));return true;}
  if((w&0x7f800000)==0x12800000 && ((w>>31)||((w>>21)&3)<2)){uint64_t v=~(uint64_t((w>>5)&65535)<<(((w>>21)&3)*16));write(d,(w>>31)?v:uint32_t(v));return true;}
  if((w&0x1f800000)==0x11000000){ // ADD/SUB immediate, including flag-setting forms
   bool wide=w>>31, sub=w&(1u<<30), flags=w&(1u<<29);
   uint64_t mask=wide?UINT64_MAX:UINT32_MAX, sign=wide?(1ULL<<63):(1ULL<<31);
   uint64_t a=(n==31?sp:read(n))&mask;
   uint64_t imm=uint64_t((w>>10)&4095)<<(((w>>22)&1)*12);
   uint64_t v=(sub?a-imm:a+imm)&mask;
   if(flags){nf=bool(v&sign);zf=v==0;cf=sub?a>=imm:v<a;vf=bool((sub?((a^imm)&(a^v)):(~(a^imm)&(a^v)))&sign);write(d,v);}
   else if(d==31)sp=v;else write(d,v);
   return true;
  }
  if((w&0x1fe00000)==0x0b200000){ // ADD/SUB extended register, including SP and CMP aliases
   bool wide=w>>31,sub=w&(1u<<30),flags=w&(1u<<29);
   unsigned bits=wide?64:32,option=(w>>13)&7,shift=(w>>10)&7;
   if(shift>4)return false;
   uint64_t mask=wide?UINT64_MAX:UINT32_MAX,sign=1ULL<<(bits-1);
   unsigned len=std::min(bits,8u<<(option&3));
   uint64_t smallMask=len==64?UINT64_MAX:(1ULL<<len)-1;
   uint64_t b=read((w>>16)&31)&smallMask;
   if((option&4)&&(b&(1ULL<<(len-1))))b|=~smallMask;
   b=(b<<shift)&mask;
   uint64_t a=(n==31?sp:read(n))&mask,v=(sub?a-b:a+b)&mask;
   if(flags){nf=bool(v&sign);zf=v==0;cf=sub?a>=b:v<a;vf=bool((sub?((a^b)&(a^v)):(~(a^b)&(a^v)))&sign);write(d,v);}
   else if(d==31)sp=v;else write(d,v);
   return true;
  }
  if((w&0x3fe00410)==0x3a400000){ // CCMN/CCMP register or immediate
   bool wide=w>>31,sub=w&(1u<<30);
   if(!condition((w>>12)&15)){nf=w&8;zf=w&4;cf=w&2;vf=w&1;return true;}
   uint64_t mask=wide?UINT64_MAX:UINT32_MAX,sign=wide?(1ULL<<63):(1ULL<<31);
   unsigned m=(w>>16)&31;
   uint64_t a=read(n)&mask,b=(w&(1u<<11))?m:read(m)&mask,v=(sub?a-b:a+b)&mask;
   nf=bool(v&sign);zf=v==0;cf=sub?a>=b:v<a;vf=bool((sub?((a^b)&(a^v)):(~(a^b)&(a^v)))&sign);
   return true;
  }
  if((w&0x7fa00000)==0x13800000){ // EXTR (including ROR immediate alias)
   unsigned bits=(w>>31)?64:32,shift=(w>>10)&63;
   if(((w>>22)&1)!=(w>>31)||shift>=bits)return false;
   uint64_t mask=bits==64?UINT64_MAX:UINT32_MAX;
   uint64_t a=read(n)&mask,b=read((w>>16)&31)&mask;
   write(d,shift?((b>>shift)|(a<<(bits-shift)))&mask:b);return true;
  }
  if((w&0x1f200000)==0x0b000000 || (w&0x1f000000)==0x0a000000){
   bool wide=w>>31, logical=(w&0x1f000000)==0x0a000000;
   unsigned bits=wide?64:32, shift=(w>>22)&3, amount=(w>>10)&63;
   if(amount>=bits||(!logical&&shift==3))return false;
   uint64_t mask=wide?UINT64_MAX:UINT32_MAX, sign=uint64_t(1)<<(bits-1);
   uint64_t a=read(n)&mask,b=read((w>>16)&31)&mask;
   if(amount){switch(shift){case 0:b=(b<<amount)&mask;break;case 1:b>>=amount;break;case 2:b=(b>>amount)|((b&sign)?(mask^(mask>>amount)):0);break;case 3:b=((b>>amount)|(b<<(bits-amount)))&mask;break;}}
   uint64_t v; bool flags;
   if(logical){
    if(w&(1u<<21))b=(~b)&mask;
    unsigned op=(w>>29)&3;flags=op==3;
    v=op==1?(a|b):op==2?(a^b):(a&b);
    if(flags){cf=false;vf=false;}
   }else{
    bool sub=w&(1u<<30);flags=w&(1u<<29);v=(sub?a-b:a+b)&mask;
    if(flags){cf=sub?a>=b:v<a;vf=bool((sub?((a^b)&(a^v)):(~(a^b)&(a^v)))&sign);}
   }
   if(flags){nf=bool(v&sign);zf=v==0;}
   write(d,v);return true;
  }
  if((w&0x1f800000)==0x12000000){ // logical immediate: AND/ORR/EOR/ANDS
   unsigned bits=(w>>31)?64:32, N=(w>>22)&1, immr=(w>>16)&63, imms=(w>>10)&63;
   if(bits==32&&N)return false;
   unsigned pattern=(N<<6)|((~imms)&63), len=0;
   for(unsigned k=1;k<7;k++)if(pattern&(1u<<k))len=k;
   if(!len)return false;
   unsigned element=1u<<len, levels=element-1, S=imms&levels, R=immr&levels;
   if(S==levels||element>bits)return false;
   uint64_t emask=element==64?UINT64_MAX:(uint64_t(1)<<element)-1;
   uint64_t value=(uint64_t(1)<<(S+1))-1;
   if(R)value=((value>>R)|(value<<(element-R)))&emask;
   uint64_t mask=0;for(unsigned pos=0;pos<bits;pos+=element)mask|=value<<pos;
   uint64_t a=read(n)&(bits==64?UINT64_MAX:UINT32_MAX), v;
   unsigned op=(w>>29)&3;v=op==1?a|mask:op==2?a^mask:a&mask;
   if(op==3){nf=bool(v&(uint64_t(1)<<(bits-1)));zf=v==0;cf=vf=false;}
   write(d,v);return true;
  }
  if((w&0x1f800000)==0x13000000){ // SBFM / BFM / UBFM and aliases
   unsigned bits=(w>>31)?64:32,op=(w>>29)&3,R=(w>>16)&63,S=(w>>10)&63;
   if(op==3||((w>>22)&1)!=(w>>31)||R>=bits||S>=bits)return false;
   auto ones=[](unsigned count){return count==64?UINT64_MAX:(1ULL<<count)-1;};
   uint64_t mask=ones(bits),src=read(n)&mask,dst=read(d)&mask;
   auto rotate=[&](uint64_t v){return R?((v>>R)|(v<<(bits-R)))&mask:v;};
   uint64_t wm=rotate(ones(S+1)),tm=ones(((S-R)&(bits-1))+1);
   uint64_t bot=rotate(src)&wm,top=0;
   if(op==0)top=(src&(1ULL<<S))?mask:0;
   if(op==1){bot|=dst&~wm;top=dst;}
   write(d,((top&~tm)|(bot&tm))&mask);return true;
  }
  if((w&0x7fe00000)==0x5ac00000){ // RBIT, REV16/32/64, CLZ, CLS
   unsigned bits=(w>>31)?64:32, op=(w>>10)&63;
   uint64_t mask=bits==64?UINT64_MAX:UINT32_MAX,a=read(n)&mask,v=0;
   if((w>>16&31)!=0||op>5||(op==3&&bits==32))return false;
   if(op==0){for(unsigned i=0;i<bits;i++)v=(v<<1)|((a>>i)&1);}
   else if(op<=3){unsigned group=1u<<op;for(unsigned i=0;i<bits/8;i++){unsigned j=(i/group)*group+group-1-i%group;v|=((a>>(8*i))&255)<<(8*j);}}
   else {if(op==5&&((a>>(bits-1))&1))a=(~a)&mask;unsigned count=0;while(count<bits&&!(a&(1ULL<<(bits-1-count))))++count;v=op==5?count-1:count;}
   write(d,v);return true;
  }
  if((w&0x1fe0fc00)==0x1a000000){ // ADC / ADCS / SBC / SBCS
   bool wide=w>>31,sub=w&(1u<<30),flags=w&(1u<<29);
   uint64_t mask=wide?UINT64_MAX:UINT32_MAX,sign=wide?(1ULL<<63):(1ULL<<31);
   uint64_t a=read(n)&mask,b=read((w>>16)&31)&mask,carry=cf?1:0;
   if(sub)b=(~b)&mask;
   uint64_t partial=(a+b)&mask,v=(partial+carry)&mask;
   if(flags){nf=bool(v&sign);zf=v==0;cf=partial<a||v<partial;vf=bool((~(a^b)&(a^v))&sign);}
   write(d,v);return true;
  }
  // Widening integer multiply-accumulate. Arithmetic wraps modulo 2^64.
  const uint32_t longMul=w&0xffe00000u;
  if(longMul==0x9b200000u||longMul==0x9ba00000u){ // SMADDL/SMSUBL/UMADDL/UMSUBL
   uint64_t a=uint32_t(read(n)),b=uint32_t(read((w>>16)&31));
   if(longMul==0x9b200000u){
    if(a&0x80000000u)a|=0xffffffff00000000ULL;
    if(b&0x80000000u)b|=0xffffffff00000000ULL;
   }
   const uint64_t product=a*b,acc=read((w>>10)&31);
   write(d,(w&(1u<<15))?acc-product:acc+product);return true;
  }
  const uint32_t highMul=w&0xffe0fc00u;
  if(highMul==0x9b407c00u||highMul==0x9bc07c00u){ // SMULH/UMULH
   const uint64_t a=read(n),b=read((w>>16)&31);
   // Compute unsigned high half using 32-bit limbs (no host-specific intrinsics).
   const uint64_t a0=uint32_t(a),a1=a>>32,b0=uint32_t(b),b1=b>>32;
   const uint64_t low=a0*b0,t=a1*b0+(low>>32);
   const uint64_t mid=a0*b1+uint32_t(t);
   uint64_t hi=a1*b1+(t>>32)+(mid>>32);
   if(highMul==0x9b407c00u){ // signed high half via modular correction
    if(a>>63)hi-=b;
    if(b>>63)hi-=a;
   }
   write(d,hi);return true;
  }
  if((w&0x7fe00000)==0x1b000000){ // MADD/MSUB (MUL/MNEG aliases)
   uint64_t product=read(n)*read((w>>16)&31), a=read((w>>10)&31);
   uint64_t v=(w&(1u<<15))?a-product:a+product;
   write(d,(w>>31)?v:uint32_t(v));return true;
  }
  if((w&0x7fe0fc00)==0x1ac00800 || (w&0x7fe0fc00)==0x1ac00c00 ||
     (w&0x7fe0f000)==0x1ac02000){ // UDIV/SDIV and LSLV/LSRV/ASRV/RORV
   unsigned bits=(w>>31)?64:32, op=(w>>10)&63;
   uint64_t mask=bits==64?UINT64_MAX:UINT32_MAX, sign=uint64_t(1)<<(bits-1);
   uint64_t a=read(n)&mask,b=read((w>>16)&31)&mask,v=0;
   if(op==2){if(b)v=a/b;}
   else if(op==3){if(b){bool negA=bool(a&sign),negB=bool(b&sign);uint64_t aa=negA?(-a)&mask:a,bb=negB?(-b)&mask:b;v=aa/bb;if(negA!=negB)v=-v;}}
   else {unsigned shift=b&(bits-1);v=a;if(shift){switch(op){case 8:v=a<<shift;break;case 9:v=a>>shift;break;case 10:v=(a>>shift)|((a&sign)?(mask^(mask>>shift)):0);break;case 11:v=(a>>shift)|(a<<(bits-shift));break;default:return false;}}}
   write(d,v&mask);return true;
  }
  if((w&0x1f000000)==0x10000000){ // ADR / ADRP
   int64_t off=((w>>29)&3)|(((w>>5)&0x7ffff)<<2);
   if(off&(1<<20))off-=1LL<<21;
   uint64_t base=pc-4;
   if(w>>31){base&=~uint64_t(4095);off*=4096;}
   write(d,base+off);return true;
  }
  if((w&0x7fe00c00)==0x1a800000 || (w&0x7fe00c00)==0x1a800400 || (w&0x7fe00c00)==0x5a800000 || (w&0x7fe00c00)==0x5a800400){ // CSEL / CSINC / CSINV / CSNEG
   uint64_t v=read(n);
   if(!condition((w>>12)&15)){v=read((w>>16)&31);if(w&(1u<<30))v=~v;if(w&(1u<<10))v++;}
   write(d,(w>>31)?v:uint32_t(v));return true;
  }
  if((w&0xff000010)==0x54000000){ // B.cond
   int64_t off=(w>>5)&0x7ffff;if(off&(1<<18))off-=1LL<<19;
   if(condition(w&15))pc=pc-4+off*4;
   return true;
  }
  if((w&0x7e000000)==0x36000000){ // TBZ/TBNZ
   unsigned bit=((w>>31)<<5)|((w>>19)&31);
   int64_t off=(w>>5)&0x3fff;if(off&(1<<13))off-=1LL<<14;
   if(bool((read(d)>>bit)&1)==bool(w&(1u<<24)))pc=pc-4+off*4;
   return true;
  }
  if((w&0x7e000000)==0x34000000){ // CBZ/CBNZ
   uint64_t v=read(d);if(!(w>>31))v=uint32_t(v);
   int64_t off=(w>>5)&0x7ffff;if(off&(1<<18))off-=1LL<<19;
   if((v!=0)==bool(w&(1u<<24))) {pc=pc-4+off*4;} return true;
  }
  if((w&0xfffffc1f)==0xd61f0000 || (w&0xfffffc1f)==0xd63f0000){uint64_t target=read(n);if(w&(1u<<21))write(30,pc);pc=target;return true;}
  if((w&0xfc000000)==0x14000000 || (w&0xfc000000)==0x94000000){int64_t off=w&0x03ffffff;if(off&(1<<25))off-=1LL<<26;if(w&0x80000000)write(30,pc);pc=pc-4+off*4;return true;}
  if((w&0xfffffc1f)==0xd65f0000){pc=read(n);return true;}
  // FP status/control. Non-default FPCR writes are deliberately unsupported.
  if((w&0xffffffe0u)==0xd53b4400u){write(d,0);return true;}
  if((w&0xffffffe0u)==0xd51b4400u)return read(d)==0;
  if((w&0xffffffe0u)==0xd53b4420u){write(d,fpsr);return true;}
  if((w&0xffffffe0u)==0xd51b4420u){fpsr=uint32_t(read(d))&fpStatusMask;return true;}
  const auto scalarFp=w&0xffa0fc00u;
  if(scalarFp==0x1e202800u||scalarFp==0x1e203800u||scalarFp==0x1e200800u||scalarFp==0x1e201800u){
   ScopedFp env;if(!env.valid)return false;
   unsigned op=scalarFp==0x1e202800u?0:scalarFp==0x1e203800u?1:scalarFp==0x1e200800u?2:3;
   const auto a=simd[n],b=simd[(w>>16)&31];Vector out{};
   if(w&(1u<<22))putLane(out,fpArithmetic(lane<double>(a),lane<double>(b),op));
   else putLane(out,fpArithmetic(lane<float>(a),lane<float>(b),op));
   accumulateFpFlags();simd[d]=out;return true;
  }
  const auto unaryFp=w&0xffbffc00u;
  if(unaryFp==0x1e204000u||unaryFp==0x1e20c000u||unaryFp==0x1e214000u){
   const unsigned bytes=(w&(1u<<22))?8:4;Vector out{};
   std::copy_n(simd[n].begin(),bytes,out.begin());
   if(unaryFp==0x1e20c000u)out[bytes-1]&=0x7f;
   if(unaryFp==0x1e214000u)out[bytes-1]^=0x80;
   simd[d]=out;return true;
  }
  if((w&0xffa0fc07u)==0x1e202000u){
   bool zero=w&8u;if(zero&&((w>>16)&31))return false;
   ScopedFp env;if(!env.valid)return false;
   if(w&(1u<<22))compareFp<double>(simd[n],simd[(w>>16)&31],zero,w&16u);
   else compareFp<float>(simd[n],simd[(w>>16)&31],zero,w&16u);
   return true;
  }
  const auto fpMove=w&0xfffffc00u;
  if(fpMove==0x1e260000u||fpMove==0x1e270000u||fpMove==0x9e660000u||fpMove==0x9e670000u){
   const unsigned bytes=(w>>31)?8:4;
   if(w&(1u<<16)){simd[d].fill(0);auto value=read(n);for(unsigned i=0;i<bytes;++i)simd[d][i]=uint8_t(value>>(8*i));}
   else{uint64_t value=0;for(unsigned i=0;i<bytes;++i)value|=uint64_t(simd[n][i])<<(8*i);write(d,value);}
   return true;
  }
  const auto vectorFp=w&0xbfa0fc00u;
  if(vectorFp==0x0e20d400u||vectorFp==0x0ea0d400u||vectorFp==0x2e20dc00u||vectorFp==0x2e20fc00u){
   unsigned bytes=(w&(1u<<30))?16:8;bool wide=w&(1u<<22);if(wide&&bytes==8)return false;
   ScopedFp env;if(!env.valid)return false;
   unsigned op=vectorFp==0x0e20d400u?0:vectorFp==0x0ea0d400u?1:vectorFp==0x2e20dc00u?2:3;
   const auto a=simd[n],b=simd[(w>>16)&31];Vector out{};
   for(unsigned i=0;i<bytes;i+=wide?8:4){
    if(wide)putLane(out,fpArithmetic(lane<double>(a,i),lane<double>(b,i),op),i);
    else putLane(out,fpArithmetic(lane<float>(a,i),lane<float>(b,i),op),i);
   }
   accumulateFpFlags();simd[d]=out;return true;
  }
  // Advanced SIMD integer ADD/SUB, modulo each lane width. No flag updates.
  const auto vectorInt=w&0xbf20fc00u;
  if(vectorInt==0x0e208400u||vectorInt==0x2e208400u){
   const unsigned bytes=(w&(1u<<30))?16:8,width=1u<<((w>>22)&3);
   if(width==8&&bytes==8)return false; // reserved 1D vector encoding
   const auto& a=simd[n];const auto& b=simd[(w>>16)&31];Vector out{};
   for(unsigned i=0;i<bytes;i+=width){
    uint64_t x=0,y=0;for(unsigned j=0;j<width;++j){x|=uint64_t(a[i+j])<<(8*j);y|=uint64_t(b[i+j])<<(8*j);}
    const auto result=vectorInt==0x0e208400u?x+y:x-y;
    for(unsigned j=0;j<width;++j)out[i+j]=uint8_t(result>>(8*j));
   }
   simd[d]=out;return true;
  }
  // SIMD integer comparison masks, independent of guest condition flags.
  if(vectorInt==0x2e208c00u||vectorInt==0x0e208c00u||
     vectorInt==0x0e203400u||vectorInt==0x0e203c00u||
     vectorInt==0x2e203400u||vectorInt==0x2e203c00u){
   const unsigned bytes=(w&(1u<<30))?16:8,width=1u<<((w>>22)&3);
   if(width==8&&bytes==8)return false;
   const auto& a=simd[n];const auto& b=simd[(w>>16)&31];Vector out{};
   const uint64_t sign=uint64_t{1}<<(width*8-1);
   for(unsigned i=0;i<bytes;i+=width){
    uint64_t x=0,y=0;for(unsigned j=0;j<width;++j){x|=uint64_t(a[i+j])<<(8*j);y|=uint64_t(b[i+j])<<(8*j);}
    bool match=false;
    switch(vectorInt){
     case 0x2e208c00u:match=x==y;break; // CMEQ
     case 0x0e208c00u:match=(x&y)!=0;break; // CMTST
     case 0x0e203400u:match=(x^sign)>(y^sign);break; // CMGT
     case 0x0e203c00u:match=(x^sign)>=(y^sign);break; // CMGE
     case 0x2e203400u:match=x>y;break; // CMHI
     case 0x2e203c00u:match=x>=y;break; // CMHS
    }
    std::fill_n(out.begin()+i,width,match?0xff:0);
   }
   simd[d]=out;return true;
  }
  // EXT concatenates the active portions of the two input vectors.
  if((w&0xbfe08400u)==0x2e000000u){
   const unsigned bytes=(w&(1u<<30))?16:8,offset=(w>>11)&15;
   if(offset>=bytes)return false;
   const auto& a=simd[n];const auto& b=simd[(w>>16)&31];Vector out{};
   for(unsigned i=0;i<bytes;++i)out[i]=i+offset<bytes?a[i+offset]:b[i+offset-bytes];
   simd[d]=out;return true;
  }
  // ZIP/UZP/TRN: interleave, deinterleave or transpose vector lanes.
  const auto permute=w&0xbf20fc00u;
  if(permute==0x0e003800u||permute==0x0e007800u||
     permute==0x0e001800u||permute==0x0e005800u||
     permute==0x0e002800u||permute==0x0e006800u){
   const unsigned bytes=(w&(1u<<30))?16:8,width=1u<<((w>>22)&3),count=bytes/width;
   if(count<2)return false;
   const auto& a=simd[n];const auto& b=simd[(w>>16)&31];Vector out{};
   const unsigned part=(w>>14)&1;
   for(unsigned i=0;i<count;++i){
    unsigned index=0;bool second=false;
    if(permute==0x0e003800u||permute==0x0e007800u){index=part*(count/2)+i/2;second=i%2;}
    else if(permute==0x0e001800u||permute==0x0e005800u){index=2*(i%(count/2))+part;second=i>=count/2;}
    else{index=2*(i/2)+part;second=i%2;}
    const auto& src=second?b:a;
    std::copy_n(src.begin()+index*width,width,out.begin()+i*width);
   }
   simd[d]=out;return true;
  }
  // AArch64 SIMD register transport and bitwise operations.
  const unsigned vecLogic=w&0xbfe0fc00u;
  if(vecLogic==0x0e201c00u||vecLogic==0x0e601c00u||vecLogic==0x0ea01c00u||vecLogic==0x0ee01c00u||vecLogic==0x2e201c00u){
   const auto a=simd[n],b=simd[(w>>16)&31];Vector out{};
   unsigned bytes=(w&(1u<<30))?16:8;
   for(unsigned i=0;i<bytes;++i){
    switch(vecLogic){
     case 0x0e201c00u:out[i]=a[i]&b[i];break;
     case 0x0e601c00u:out[i]=a[i]&~b[i];break;
     case 0x0ea01c00u:out[i]=a[i]|b[i];break;
     case 0x0ee01c00u:out[i]=a[i]|~b[i];break;
     case 0x2e201c00u:out[i]=a[i]^b[i];break;
    }
   }
   simd[d]=out;return true;
  }
  if((w&0xbff8fc00u)==0x0f00e400u){ // MOVI Vd.8B/16B, #imm8
   unsigned bytes=(w&(1u<<30))?16:8;
   simd[d].fill(0);std::fill_n(simd[d].begin(),bytes,uint8_t(((w>>16)&7)*32+((w>>5)&31)));return true;
  }
  // SIMD/FP load and store, pair forms. Validate whole transfer before mutation.
  auto vectorLoad=[&](unsigned reg,uint64_t addr,unsigned bytes){
   simd[reg].fill(0);std::copy_n(memory.begin()+addr,bytes,simd[reg].begin());
  };
  auto vectorStore=[&](unsigned reg,uint64_t addr,unsigned bytes){
   if(exclusiveSize&&addr<exclusiveAddress+exclusiveSize&&exclusiveAddress<addr+bytes)clearExclusive();
   std::copy_n(simd[reg].begin(),bytes,memory.begin()+addr);
  };
  if((w&0x3e000000u)==0x2c000000u){
   unsigned opc=w>>30,mode=(w>>23)&3,t2=(w>>10)&31;bool loading=w&(1u<<22);
   if(opc==3||(loading&&d==t2))return false;
   unsigned bytes=4u<<opc;
   int64_t off=(w>>15)&127;if(off&64)off-=128;off*=bytes;
   uint64_t base=n==31?sp:read(n),addr=mode==1?base:base+off;
   if(!canAccess(addr,2*bytes,loading?Read:Write))return false;
   if(loading){vectorLoad(d,addr,bytes);vectorLoad(t2,addr+bytes,bytes);}
   else{vectorStore(d,addr,bytes);vectorStore(t2,addr+bytes,bytes);}
   if(mode==1||mode==3){if(n==31)sp=base+off;else write(n,base+off);}
   return true;
  }
  const bool vecUnsigned=(w&0x3f000000u)==0x3d000000u,vecOther=(w&0x3f000000u)==0x3c000000u;
  if(vecUnsigned||vecOther){
   unsigned scale=w>>30,op=(w>>22)&3,mode=(w>>10)&3;
   if(op>=2){if(scale!=0)return false;scale=4;}
   unsigned bytes=1u<<scale;bool loading=op&1,writeback=false;
   uint64_t base=n==31?sp:read(n),addr=base,updated=base;
   if(vecUnsigned)addr+=uint64_t((w>>10)&4095)*bytes;
   else if(w&(1u<<21)){
    if(mode!=2)return false;
    unsigned option=(w>>13)&7;uint64_t offset=read((w>>16)&31);
    if(option==2)offset=uint32_t(offset);
    else if(option==6){offset=uint32_t(offset);if(offset&(1ULL<<31))offset|=0xffffffff00000000ULL;}
    else if(option!=3&&option!=7)return false;
    if(w&(1u<<12))offset<<=scale;
    addr+=offset;
   }else{
    if(mode==2)return false;
    int64_t off=(w>>12)&511;if(off&256)off-=512;
    updated=base+off;writeback=mode!=0;if(mode!=1)addr=updated;
   }
   if(!canAccess(addr,bytes,loading?Read:Write))return false;
   if(loading)vectorLoad(d,addr,bytes);else vectorStore(d,addr,bytes);
   if(writeback){if(n==31)sp=updated;else write(n,updated);}
   return true;
  }
  if((w&0x3f000000u)==0x1c000000u){
   unsigned opc=w>>30;if(opc==3)return false;
   unsigned bytes=4u<<opc;int64_t off=(w>>5)&0x7ffff;if(off&(1<<18))off-=1LL<<19;
   uint64_t addr=pc-4+off*4;if(!canAccess(addr,bytes,Read))return false;
   vectorLoad(d,addr,bytes);return true;
  }
  if((w&0x3e000000)==0x28000000){ // integer STP/LDP, LDPSW, STNP/LDNP
   unsigned opc=w>>30, mode=(w>>23)&3, t2=(w>>10)&31;
   bool loading=w&(1u<<22);
   // opc=1 is LDPSW only; the non-temporal form is unallocated.
   if(opc==3||(opc==1&&(!loading||mode==0)))return false;
   const bool writeback=mode==1||mode==3;
   unsigned size=opc==2?8:4;
   int64_t off=(w>>15)&127;if(off&64)off-=128;off*=size;
   uint64_t base=n==31?sp:read(n), a=mode==1?base:base+off;
   if(!canAccess(a,2*size,loading?Read:Write))return false;
   if(writeback&&n!=31&&(n==d||n==t2))return false;
   if(loading&&d==t2)return false;
   if(loading){uint64_t v,u;load(a,v,size);load(a+size,u,size);
    if(opc==1){if(v&0x80000000ULL)v|=0xffffffff00000000ULL;if(u&0x80000000ULL)u|=0xffffffff00000000ULL;}
    write(d,v);write(t2,u);}
   else {store(a,read(d),size);store(a+size,read(t2),size);}
   if(writeback){if(n==31)sp=base+off;else write(n,base+off);}
   return true;
  }
  // Integer loads/stores: unsigned, unscaled, pre/post-index and register offset.
  const bool unsignedOffset=(w&0x3f000000)==0x39000000;
  const bool otherOffset=(w&0x3f000000)==0x38000000;
  if(unsignedOffset||otherOffset){
   unsigned size=1u<<(w>>30),op=(w>>22)&3,mode=(w>>10)&3;
   if((op==2&&size==8)||(op==3&&size>=4))return false; // PRFM/reserved
   uint64_t base=n==31?sp:read(n),addr=base,updated=base,v=0;
   bool writeback=false;
   if(unsignedOffset)addr+=uint64_t((w>>10)&4095)*size;
   else if(w&(1u<<21)){
    if(mode!=2)return false;
    unsigned option=(w>>13)&7;uint64_t offset=read((w>>16)&31);
    if(option==2)offset=uint32_t(offset); // UXTW
    else if(option==6){offset=uint32_t(offset);if(offset&(1ULL<<31))offset|=0xffffffff00000000ULL;} // SXTW
    else if(option!=3&&option!=7)return false; // LSL / SXTX
    if(w&(1u<<12))offset<<=(w>>30);
    addr+=offset;
   }else{
    if(mode==2)return false; // unprivileged form not modeled
    int64_t off=(w>>12)&511;if(off&256)off-=512;
    updated=base+off;writeback=mode!=0;
    if(mode!=1)addr=updated;
    if(writeback&&n!=31&&n==d)return false; // constrained unpredictable overlap
   }
   if(op==0){if(!store(addr,read(d),size))return false;}
   else{
    if(!load(addr,v,size))return false;
    if(op>=2&&(v&(1ULL<<(size*8-1))))v|=UINT64_MAX<<(size*8);
    if(op==3)v=uint32_t(v);
    write(d,v);
   }
   if(writeback){if(n==31)sp=updated;else write(n,updated);}
   return true;
  }
  if((w&0x3f000000)==0x18000000){ // PC-relative integer literal loads
   unsigned op=w>>30;if(op==3)return false;
   int64_t off=(w>>5)&0x7ffff;if(off&(1<<18))off-=1LL<<19;
   uint64_t v;if(!load(pc-4+off*4,v,op==1?8:4))return false;
   if(op==2&&(v&(1ULL<<31)))v|=0xffffffff00000000ULL;
   write(d,v);return true;
  }
  return w==0xd503201f;
 }
};
inline bool selftest(){Core c;return c.step(0xd2800540)&&c.read(0)==42&&c.step(0x91000c01)&&c.read(1)==45&&c.step(0xd1000422)&&c.read(2)==44&&!c.step(0xffffffff);}
