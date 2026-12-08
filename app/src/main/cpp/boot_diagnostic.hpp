#pragma once
#include "nro_loader.hpp"
#include <sstream>
namespace kodama {
inline std::vector<uint8_t> diagnosticNro(){
 std::vector<uint8_t> f(0xa0);
 auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;i++)f[p+i]=uint8_t(v>>(i*8));};
 put(0,0x14000020);put(0x10,0x304f524e);put(0x18,0xa0);
 put(0x24,0x90);put(0x28,0x90);put(0x2c,8);put(0x30,0x98);put(0x34,8);put(0x38,16);
 put(0x80,0xd2800540);put(0x84,0x91000c00);put(0x88,0xd40000e1);
 return f;
}
struct BootResult {
 enum State {Exited,Rejected,Fault,Limit} state;
 uint64_t steps=0,pc=0,x0=0;
 std::string detail;
};
inline std::string describeStop(const Core::StopInfo& stop){
 std::ostringstream out;
 switch(stop.reason){
  case Core::StopReason::Halted:out<<"Guest halted";break;
  case Core::StopReason::Stalled:out<<"Guest scheduler stalled";break;
  case Core::StopReason::MisalignedFetch:out<<"Misaligned instruction fetch";break;
  case Core::StopReason::FetchDenied:out<<"Instruction fetch outside executable memory";break;
  case Core::StopReason::Breakpoint:out<<"Guest breakpoint (BRK #0x"<<std::hex<<((stop.instruction>>5)&0xffff)<<")";break;
  case Core::StopReason::ServiceRejected:out<<"Rejected guest service (SVC #0x"<<std::hex<<((stop.instruction>>5)&0xffff)<<")";break;
  case Core::StopReason::InstructionRejected:out<<"Unsupported instruction or invalid execution operands/memory access";break;
  default:out<<"Unknown diagnostic stop";break;
 }
 if(stop.hasInstruction)out<<"; opcode 0x"<<std::hex<<stop.instruction;
 return out.str();
}
inline BootResult runDiagnosticNro(const std::vector<uint8_t>& f,unsigned budget=1000){
 Core c;std::string error;
 if(!loadNro(f,c,error))return {BootResult::Rejected,0,0,0,error};
 unsigned steps=0;
 for(;steps<std::min(budget,1000u)&&!c.halted;steps++){
  if(!c.tick())return {BootResult::Fault,steps,c.pc,c.read(0),describeStop(c.lastStop)};
 }
 return {c.halted?BootResult::Exited:BootResult::Limit,steps,c.pc,c.read(0),c.halted?"Guest halted":"Instruction budget reached"};
}
inline std::string bootDiagnostic(){
 const auto result=runDiagnosticNro(diagnosticNro());
 std::ostringstream out;
 out<<((result.state==BootResult::Exited&&result.x0==45&&result.steps==4)?"PASS":"FAIL")
    <<": built-in synthetic NRO execution\nInstructions: "<<result.steps<<"\nX0: "<<result.x0<<" (expected 45)\n"<<result.detail;
 return out.str();
}
}
