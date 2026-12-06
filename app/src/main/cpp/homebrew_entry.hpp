#pragma once
#include "core.hpp"
namespace kodama {
// Minimal standalone entry context, not a complete hbloader/libnx runtime.
// The first, reserved TLR slot is used for two 24-byte loader config entries.
// Guest startup can read the config; the active thread's TLR begins after it.
constexpr uint32_t standaloneMainHandle=0x80;
inline bool prepareStandaloneEntry(Core& c,bool nro){
 if(!c.horizonTestMode||c.currentThread!=0||c.threads[0].handle||!c.enableThreadLocal())return false;
 const auto config=c.tlrBase;
 if(!c.canAccess(config,48,Core::Write))return false;
 std::fill_n(c.memory.begin()+config,48,0);
 if(nro){
  // MainThreadHandle (1), flags 0, value[0] handle; EndOfList (0).
  c.store(config,1,4);c.store(config+8,standaloneMainHandle,8);
  c.write(0,config);c.write(1,UINT64_MAX);
 }else{c.write(0,0);c.write(1,standaloneMainHandle);}
 c.threads[0].handle=standaloneMainHandle;
 c.write(30,0); // no loader return trampoline; guest must exit through SVC
 return true;
}
}
