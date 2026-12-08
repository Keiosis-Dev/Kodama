#pragma once
#include <vulkan/vulkan.h>
#include <string>
#include <vector>
#include <mutex>
#include "vulkan_smoke.hpp"
#include "vulkan_compute.hpp"
inline std::string probeVulkan(const std::string& cachePath={}){
 static std::mutex probeMutex;std::lock_guard<std::mutex> lock(probeMutex);
 VkApplicationInfo app{}; app.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO; app.pApplicationName="Kodama"; app.apiVersion=VK_API_VERSION_1_0;
 VkInstanceCreateInfo ci{}; ci.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; ci.pApplicationInfo=&app;
 VkInstance instance=VK_NULL_HANDLE; VkResult result=vkCreateInstance(&ci,nullptr,&instance);
 if(result!=VK_SUCCESS)return "Vulkan instance failed: "+std::to_string(result);
 struct Guard{VkInstance i; ~Guard(){vkDestroyInstance(i,nullptr);}} guard{instance};
 uint32_t count=0; result=vkEnumeratePhysicalDevices(instance,&count,nullptr);
 if(result!=VK_SUCCESS||!count||count>256)return "No usable Vulkan device enumeration";
 std::vector<VkPhysicalDevice> devices(count); result=vkEnumeratePhysicalDevices(instance,&count,devices.data());
 if(result!=VK_SUCCESS)return "Vulkan enumeration failed: "+std::to_string(result);
 std::string out;
 for(uint32_t i=0;i<count;i++){
  VkPhysicalDeviceProperties p{}; vkGetPhysicalDeviceProperties(devices[i],&p);
  uint32_t n=0; vkGetPhysicalDeviceQueueFamilyProperties(devices[i],&n,nullptr);
  if(n>256)continue;
  std::vector<VkQueueFamilyProperties> queues(n); if(n)vkGetPhysicalDeviceQueueFamilyProperties(devices[i],&n,queues.data());
  bool graphics=false; uint32_t family=0; for(uint32_t q=0;q<n;q++)if(queues[q].queueCount&&(queues[q].queueFlags&VK_QUEUE_GRAPHICS_BIT)){graphics=true;family=q;break;}
  bool compute=false; uint32_t computeFamily=0; for(uint32_t q=0;q<n;q++)if(queues[q].queueCount&&(queues[q].queueFlags&VK_QUEUE_COMPUTE_BIT)){compute=true;computeFamily=q;break;}
  out+=std::string(p.deviceName)+"\nVulkan "+std::to_string(VK_VERSION_MAJOR(p.apiVersion))+"."+std::to_string(VK_VERSION_MINOR(p.apiVersion))+"."+std::to_string(VK_VERSION_PATCH(p.apiVersion))+"\nVendor ID: "+std::to_string(p.vendorID)+" / driver version (raw): "+std::to_string(p.driverVersion)+"\nGraphics queue: "+(graphics?"yes":"no")+"\nGPU smoke test: "+(graphics?smokeVulkan(devices[i],family):"skipped")+"\nCompute queue: "+(compute?"yes":"no")+"\nPrivate shader dispatch: "+(compute?kodama::shader::smokeCompute(devices[i],computeFamily,cachePath):"skipped")+"\n\n";
 }
 return out.empty()?"No device details available":out;
}
