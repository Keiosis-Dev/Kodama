#include "app/src/main/cpp/shader_ir.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace kodama::shader;
// Independent reader for the emitted arithmetic subset, not a full validator.
static uint32_t run(const std::vector<uint32_t>& w,uint32_t input){
 assert(w.size()>5&&w[0]==0x07230203&&w[1]==0x10000&&w[4]==0&&w[3]<=270);
 std::vector<uint32_t> val(w[3]);std::vector<bool> known(w[3]);
 auto set=[&](uint32_t id,uint32_t x){assert(id>0&&id<w[3]&&!known[id]);known[id]=true;val[id]=x;};
 auto get=[&](uint32_t id){assert(id>0&&id<w[3]&&known[id]);return val[id];};
 bool stored=false,ended=false;uint32_t result=0;
 for(size_t i=5;i<w.size();){uint32_t count=w[i]>>16,op=w[i]&65535;assert(count&&count<=w.size()-i&&!ended);const uint32_t* a=w.data()+i+1;
 switch(op){case 43:assert(count==4&&a[0]==2);set(a[1],a[2]);break;case 65:assert(count==5&&a[0]==5&&a[2]==9);set(a[1],get(a[3]));break;
 case 61:assert(count==4&&a[0]==2&&get(a[2])==0);set(a[1],input);break;
 case 128:case 130:case 132:case 197:case 198:case 199:{assert(count==5&&a[0]==2);uint32_t l=get(a[2]),r=get(a[3]);uint32_t x=op==128?l+r:op==130?l-r:op==132?l*r:op==197?l|r:op==198?l^r:l&r;set(a[1],x);break;}
 case 62:assert(count==3&&!stored&&get(a[0])==1);result=get(a[1]);stored=true;break;case 56:assert(count==1&&stored);ended=true;break;default:break;}i+=count;}
 assert(stored&&ended);return result;
}
int main(){assert(diagnostic());std::vector<uint32_t> w;uint32_t value=0;
 Program all={{Op::Input},{Op::Constant,0xffffffffu},{Op::Add,0,1},{Op::Sub,2,1},{Op::Mul,3,1},{Op::And,4,1},{Op::Or,5,0},{Op::Xor,6,1}};
 assert(compile(all,w)&&evaluate(all,42,value)&&run(w,42)==value);
 assert(compile({{Op::Constant,42}},w)&&run(w,7)==42);assert(compile({{Op::Input}},w)&&run(w,99)==99);
 std::mt19937 rng(90210);for(int t=0;t<500;++t){Program p={{Op::Input},{Op::Constant,uint32_t(rng())}};for(uint32_t i=2;i<64;++i)p.push_back({static_cast<Op>(2+rng()%6),uint32_t(rng()%i),uint32_t(rng()%i)});uint32_t input=rng();assert(compile(p,w)&&evaluate(p,input,value)&&run(w,input)==value);std::vector<uint32_t> again;assert(compile(p,again)&&again==w);}
 auto old=w;value=123;for(const Program& bad:std::vector<Program>{{},{{Op::Add,0,0}},{{Op::Input,1}},{{Op::Constant,1,1}},{{static_cast<Op>(99)}},Program(257,{Op::Input})}){assert(!compile(bad,w)&&w==old);assert(!evaluate(bad,0,value)&&value==123);}
 assert(compile(Program(256,{Op::Input}),w)&&run(w,42)==42);std::cout<<"Shader IR: 500 differential programs, deterministic emission, bounds and invalid IR passed\n";
}
