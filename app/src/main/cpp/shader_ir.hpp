#pragma once
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>
// Private straight-line integer IR, not a guest GPU instruction decoder.
namespace kodama::shader {
enum class Op { Input, Constant, Add, Sub, Mul, And, Or, Xor };
struct Node { Op op; uint32_t a=0,b=0; };
using Program=std::vector<Node>;
inline uint32_t opcode(Op op){switch(op){case Op::Add:return 128;case Op::Sub:return 130;case Op::Mul:return 132;case Op::And:return 199;case Op::Or:return 197;case Op::Xor:return 198;default:return 0;}}
inline bool valid(const Program& p){if(p.empty()||p.size()>256)return false;for(size_t i=0;i<p.size();++i){auto n=p[i];if(n.op==Op::Input){if(n.a||n.b)return false;}else if(n.op==Op::Constant){if(n.b)return false;}else if(!opcode(n.op)||n.a>=i||n.b>=i)return false;}return true;}
inline bool evaluate(const Program& p,uint32_t input,uint32_t& output){if(!valid(p))return false;std::vector<uint32_t> v;for(auto n:p){uint32_t x=0;switch(n.op){case Op::Input:x=input;break;case Op::Constant:x=n.a;break;case Op::Add:x=v[n.a]+v[n.b];break;case Op::Sub:x=v[n.a]-v[n.b];break;case Op::Mul:x=v[n.a]*v[n.b];break;case Op::And:x=v[n.a]&v[n.b];break;case Op::Or:x=v[n.a]|v[n.b];break;case Op::Xor:x=v[n.a]^v[n.b];break;}v.push_back(x);}output=v.back();return true;}
inline void inst(std::vector<uint32_t>& w,uint32_t op,std::initializer_list<uint32_t> args){w.push_back((uint32_t(args.size()+1)<<16)|op);w.insert(w.end(),args);}
// SPIR-V 1.0 compute module; dispatch exactly (1,1,1). Set 0 binding 0
// storage buffer: uint input at byte 0 and uint output at byte 4.
inline bool compile(const Program& p,std::vector<uint32_t>& output){
 if(!valid(p))return false;
 constexpr uint32_t vt=1,ut=2,st=3,sp=4,up=5,ft=6,z=7,o=8,buf=9,main=10,lab=11,ip=12,op=13,base=14;
 std::vector<uint32_t> w={0x07230203,0x00010000,0,base+uint32_t(p.size()),0};
 inst(w,17,{1});inst(w,14,{0,1});inst(w,15,{5,main,0x6e69616d,0});inst(w,16,{main,17,1,1,1});
 inst(w,71,{st,3});inst(w,72,{st,0,35,0});inst(w,72,{st,1,35,4});inst(w,71,{buf,34,0});inst(w,71,{buf,33,0});
 inst(w,19,{vt});inst(w,21,{ut,32,0});inst(w,30,{st,ut,ut});inst(w,32,{sp,2,st});inst(w,32,{up,2,ut});inst(w,33,{ft,vt});inst(w,43,{ut,z,0});inst(w,43,{ut,o,1});
 for(uint32_t i=0;i<p.size();++i)if(p[i].op==Op::Constant)inst(w,43,{ut,base+i,p[i].a});
 inst(w,59,{sp,buf,2});inst(w,54,{vt,main,0,ft});inst(w,248,{lab});inst(w,65,{up,ip,buf,z});inst(w,65,{up,op,buf,o});
 for(uint32_t i=0;i<p.size();++i){auto n=p[i];if(n.op==Op::Input)inst(w,61,{ut,base+i,ip});else if(n.op!=Op::Constant)inst(w,opcode(n.op),{ut,base+i,base+n.a,base+n.b});}
 inst(w,62,{op,base+uint32_t(p.size()-1)});inst(w,253,{});inst(w,56,{});output.swap(w);return true;
}
inline bool diagnostic(){Program p={{Op::Input},{Op::Constant,3},{Op::Mul,0,1},{Op::Constant,0xD4AF3701},{Op::Xor,2,3}};uint32_t value=0;std::vector<uint32_t> w;return evaluate(p,7,value)&&value==(21u^0xD4AF3701u)&&compile(p,w)&&w.size()>5&&w[0]==0x07230203;}
}
