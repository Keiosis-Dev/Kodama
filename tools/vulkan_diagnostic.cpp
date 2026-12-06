#include "../app/src/main/cpp/vulkan_probe.hpp"
#include <iostream>
int main(){const auto report=probeVulkan();std::cout<<report<<'\n';return report.find("Private shader dispatch: PASS:")!=std::string::npos&&report.find("Private shader dispatch: FAIL:")==std::string::npos?0:1;}
