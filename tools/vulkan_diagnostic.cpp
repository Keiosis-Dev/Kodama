#include "../app/src/main/cpp/vulkan_probe.hpp"
#include <iostream>
int main(int argc,char** argv){const auto report=probeVulkan(argc>1?argv[1]:"");std::cout<<report<<'\n';return report.find("Private shader dispatch: PASS:")!=std::string::npos&&report.find("Private shader dispatch: FAIL:")==std::string::npos?0:1;}
