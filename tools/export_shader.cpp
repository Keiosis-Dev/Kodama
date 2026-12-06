#include "../app/src/main/cpp/shader_ir.hpp"
#include <fstream>
#include <string>
using namespace kodama::shader;
int main(int argc,char** argv){
 if(argc!=2)return 1;
 const Program programs[]={{{Op::Input}},{{Op::Constant,42}},{{Op::Input},{Op::Constant,0xffffffffu},{Op::Add,0,1},{Op::Sub,2,1},{Op::Mul,3,1},{Op::And,4,1},{Op::Or,5,0},{Op::Xor,6,1}}};
 for(unsigned i=0;i<3;++i){std::vector<uint32_t> words;if(!compile(programs[i],words))return 2;std::ofstream f(std::string(argv[1])+"/shader"+std::to_string(i)+".spv",std::ios::binary);for(auto word:words){const unsigned char bytes[]={static_cast<unsigned char>(word),static_cast<unsigned char>(word>>8),static_cast<unsigned char>(word>>16),static_cast<unsigned char>(word>>24)};f.write(reinterpret_cast<const char*>(bytes),4);}f.close();if(!f)return 3;}
 return 0;
}
