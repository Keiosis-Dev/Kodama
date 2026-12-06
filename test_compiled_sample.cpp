#include "app/src/main/cpp/file_boot.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
int main(){
 std::ifstream f("samples/kodama_compiled_test.nro",std::ios::binary);assert(f);
 std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});
 auto r=kodama::runFileBoot(bytes);
 std::cout<<kodama::fileBootReport(bytes)<<'\n';
 assert(r.state==kodama::BootResult::Exited&&r.x0==45&&r.steps>30);
}
