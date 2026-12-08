#pragma once
#include <vulkan/vulkan.h>
#include <array>
#include <cstring>
#include <string>
#include "shader_ir.hpp"
#include "../../../../performance/kodama-v075-cache/pipeline_cache.h"
namespace kodama::shader {
// Private IR only; one workgroup, not a guest renderer.
inline std::string dispatchDiagnostic(VkPhysicalDevice physical,uint32_t family,const Program& program,uint32_t input,const std::string& cachePath={},std::string* cacheNote=nullptr){
 std::vector<uint32_t> code;uint32_t expected=0;
 if(!compile(program,code)||!evaluate(program,input,expected))return "FAIL: invalid private IR";
 struct Resources{
  VkDevice device=VK_NULL_HANDLE;VkBuffer buffer=VK_NULL_HANDLE;VkDeviceMemory memory=VK_NULL_HANDLE;
  VkDescriptorSetLayout setLayout=VK_NULL_HANDLE;VkDescriptorPool descriptors=VK_NULL_HANDLE;
  VkPipelineLayout layout=VK_NULL_HANDLE;VkShaderModule module=VK_NULL_HANDLE;VkPipeline pipeline=VK_NULL_HANDLE;VkPipelineCache cache=VK_NULL_HANDLE;
  VkCommandPool commands=VK_NULL_HANDLE;VkFence fence=VK_NULL_HANDLE;void* mapped=nullptr;bool pending=false;
  ~Resources(){if(!device)return; // Never free in-flight objects. A hung driver can block cleanup.
   if(pending)vkDeviceWaitIdle(device);
   if(mapped)vkUnmapMemory(device,memory);
   if(fence)vkDestroyFence(device,fence,nullptr);
   if(commands)vkDestroyCommandPool(device,commands,nullptr);
   if(pipeline)vkDestroyPipeline(device,pipeline,nullptr);
   if(cache)vkDestroyPipelineCache(device,cache,nullptr);
   if(module)vkDestroyShaderModule(device,module,nullptr);
   if(layout)vkDestroyPipelineLayout(device,layout,nullptr);
   if(descriptors)vkDestroyDescriptorPool(device,descriptors,nullptr);
   if(setLayout)vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
   if(buffer)vkDestroyBuffer(device,buffer,nullptr);
   if(memory)vkFreeMemory(device,memory,nullptr);
   vkDestroyDevice(device,nullptr);
  }
 }r;
 auto fail=[](const char* stage,VkResult v){return std::string("FAIL: ")+stage+" ("+std::to_string(v)+")";};
 float priority=1.f;VkDeviceQueueCreateInfo qi{};qi.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;qi.queueFamilyIndex=family;qi.queueCount=1;qi.pQueuePriorities=&priority;
 VkDeviceCreateInfo di{};di.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;di.queueCreateInfoCount=1;di.pQueueCreateInfos=&qi;
 VkResult v=vkCreateDevice(physical,&di,nullptr,&r.device);if(v!=VK_SUCCESS)return fail("compute device",v);
 VkQueue queue=VK_NULL_HANDLE;vkGetDeviceQueue(r.device,family,0,&queue);if(!queue)return "FAIL: missing compute queue";
 constexpr VkDeviceSize bytes=12; // Two shader words and a guard.
 VkBufferCreateInfo bi{};bi.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;bi.size=bytes;bi.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
 v=vkCreateBuffer(r.device,&bi,nullptr,&r.buffer);if(v!=VK_SUCCESS)return fail("storage buffer",v);
 VkMemoryRequirements req{};vkGetBufferMemoryRequirements(r.device,r.buffer,&req);
 VkPhysicalDeviceMemoryProperties mp{};vkGetPhysicalDeviceMemoryProperties(physical,&mp);
 uint32_t type=UINT32_MAX;
 for(uint32_t i=0;i<mp.memoryTypeCount;++i){auto flags=mp.memoryTypes[i].propertyFlags;if(!(req.memoryTypeBits&(1u<<i))||!(flags&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))continue;if(type==UINT32_MAX)type=i;if(flags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT){type=i;break;}}
 if(type==UINT32_MAX)return "FAIL: no host-visible storage-buffer memory";
 bool coherent=(mp.memoryTypes[type].propertyFlags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)!=0;
 VkMemoryAllocateInfo ai{};ai.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;ai.allocationSize=req.size;ai.memoryTypeIndex=type;
 v=vkAllocateMemory(r.device,&ai,nullptr,&r.memory);if(v!=VK_SUCCESS)return fail("storage memory",v);
 v=vkBindBufferMemory(r.device,r.buffer,r.memory,0);if(v!=VK_SUCCESS)return fail("storage binding",v);
 v=vkMapMemory(r.device,r.memory,0,VK_WHOLE_SIZE,0,&r.mapped);if(v!=VK_SUCCESS)return fail("storage mapping",v);
 const std::array<uint32_t,3> initial={input,~expected,0xC0DAA55Au};std::memcpy(r.mapped,initial.data(),bytes);
 VkMappedMemoryRange range{};range.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;range.memory=r.memory;range.size=VK_WHOLE_SIZE;
 if(!coherent){v=vkFlushMappedMemoryRanges(r.device,1,&range);if(v!=VK_SUCCESS)return fail("storage flush",v);}
 VkDescriptorSetLayoutBinding binding{};binding.binding=0;binding.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;binding.descriptorCount=1;binding.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;
 VkDescriptorSetLayoutCreateInfo sl{};sl.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;sl.bindingCount=1;sl.pBindings=&binding;
 v=vkCreateDescriptorSetLayout(r.device,&sl,nullptr,&r.setLayout);if(v!=VK_SUCCESS)return fail("descriptor layout",v);
 VkDescriptorPoolSize ps{};ps.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;ps.descriptorCount=1;
 VkDescriptorPoolCreateInfo dp{};dp.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;dp.maxSets=1;dp.poolSizeCount=1;dp.pPoolSizes=&ps;
 v=vkCreateDescriptorPool(r.device,&dp,nullptr,&r.descriptors);if(v!=VK_SUCCESS)return fail("descriptor pool",v);
 VkDescriptorSetAllocateInfo da{};da.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;da.descriptorPool=r.descriptors;da.descriptorSetCount=1;da.pSetLayouts=&r.setLayout;
 VkDescriptorSet set=VK_NULL_HANDLE;v=vkAllocateDescriptorSets(r.device,&da,&set);if(v!=VK_SUCCESS)return fail("descriptor set",v);
 VkDescriptorBufferInfo db{};db.buffer=r.buffer;db.range=8;
 VkWriteDescriptorSet write{};write.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;write.dstSet=set;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;write.pBufferInfo=&db;
 vkUpdateDescriptorSets(r.device,1,&write,0,nullptr);
 VkPipelineLayoutCreateInfo pl{};pl.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;pl.setLayoutCount=1;pl.pSetLayouts=&r.setLayout;
 v=vkCreatePipelineLayout(r.device,&pl,nullptr,&r.layout);if(v!=VK_SUCCESS)return fail("pipeline layout",v);
 VkShaderModuleCreateInfo sm{};sm.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;sm.codeSize=code.size()*sizeof(uint32_t);sm.pCode=code.data();
 v=vkCreateShaderModule(r.device,&sm,nullptr,&r.module);if(v!=VK_SUCCESS)return fail("shader module",v);
 VkComputePipelineCreateInfo cp{};cp.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;cp.layout=r.layout;cp.basePipelineIndex=-1;cp.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;cp.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;cp.stage.module=r.module;cp.stage.pName="main";
 // Optional cache for this synchronous diagnostic only, not the NX2 game renderer.
 VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(physical,&props);
 cache::Device identity{props.vendorID,props.deviceID,{}};
 std::copy_n(props.pipelineCacheUUID,identity.uuid.size(),identity.uuid.begin());
 std::string note="disabled";
 if(!cachePath.empty()){
  try{
   auto blob=cache::load(cachePath,identity);
   VkPipelineCacheCreateInfo ci{};ci.sType=VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
   ci.initialDataSize=blob.size();ci.pInitialData=blob.empty()?nullptr:blob.data();
   auto cv=vkCreatePipelineCache(r.device,&ci,nullptr,&r.cache);
   note=blob.empty()?"cold":"loaded";
   if(cv==VK_ERROR_DEVICE_LOST)return fail("pipeline cache device lost",cv);
   if(cv!=VK_SUCCESS){r.cache=VK_NULL_HANDLE;note="unavailable";
    if(!blob.empty()){ci.initialDataSize=0;ci.pInitialData=nullptr;
     cv=vkCreatePipelineCache(r.device,&ci,nullptr,&r.cache);
     if(cv==VK_ERROR_DEVICE_LOST)return fail("pipeline cache device lost",cv);
     if(cv==VK_SUCCESS)note="rebuilt";else r.cache=VK_NULL_HANDLE;
    }
   }
  }catch(const std::exception&){note="unavailable";}
 }
 v=vkCreateComputePipelines(r.device,r.cache,1,&cp,nullptr,&r.pipeline);if(v!=VK_SUCCESS)return fail("compute pipeline",v);
 VkCommandPoolCreateInfo pi{};pi.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;pi.queueFamilyIndex=family;
 v=vkCreateCommandPool(r.device,&pi,nullptr,&r.commands);if(v!=VK_SUCCESS)return fail("compute command pool",v);
 VkCommandBufferAllocateInfo ca{};ca.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;ca.commandPool=r.commands;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;
 VkCommandBuffer cmd=VK_NULL_HANDLE;v=vkAllocateCommandBuffers(r.device,&ca,&cmd);if(v!=VK_SUCCESS)return fail("compute command buffer",v);
 VkCommandBufferBeginInfo begin{};begin.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
 v=vkBeginCommandBuffer(cmd,&begin);if(v!=VK_SUCCESS)return fail("compute begin",v);
 VkMemoryBarrier barrier{};barrier.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER;barrier.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&barrier,0,nullptr,0,nullptr);
 vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,r.pipeline);vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,r.layout,0,1,&set,0,nullptr);vkCmdDispatch(cmd,1,1,1);
 barrier.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,nullptr,0,nullptr);
 v=vkEndCommandBuffer(cmd);if(v!=VK_SUCCESS)return fail("compute end",v);
 VkFenceCreateInfo fi{};fi.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;v=vkCreateFence(r.device,&fi,nullptr,&r.fence);if(v!=VK_SUCCESS)return fail("compute fence",v);
 VkSubmitInfo si{};si.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO;si.commandBufferCount=1;si.pCommandBuffers=&cmd;
 v=vkQueueSubmit(queue,1,&si,r.fence);if(v!=VK_SUCCESS)return fail("compute submit",v);r.pending=true;
 v=vkWaitForFences(r.device,1,&r.fence,VK_TRUE,5000000000ULL);if(v!=VK_SUCCESS)return fail("compute fence wait",v);r.pending=false;
 if(!coherent){v=vkInvalidateMappedMemoryRanges(r.device,1,&range);if(v!=VK_SUCCESS)return fail("storage invalidate",v);}
 std::array<uint32_t,3> actual{};std::memcpy(actual.data(),r.mapped,bytes);
 if(actual[0]!=initial[0]||actual[2]!=initial[2])return "FAIL: compute input or guard changed";
 if(actual[1]!=expected)return "FAIL: compute result "+std::to_string(actual[1])+" expected "+std::to_string(expected);
 if(r.cache){
  // One owner, completed dispatch; never serialize incomplete or oversized data.
  try{
   size_t size=0;
   if(vkGetPipelineCacheData(r.device,r.cache,&size,nullptr)==VK_SUCCESS&&size>=32&&size<=cache::max_payload){
    cache::Bytes blob(size);
    if(vkGetPipelineCacheData(r.device,r.cache,&size,blob.data())==VK_SUCCESS&&size<=blob.size()){
     blob.resize(size);note+=cache::save(cachePath,identity,blob)?"; saved":"; not saved";
    }else note+="; not saved";
   }else note+="; not saved";
  }catch(const std::exception&){note+="; not saved";}
 }
 if(cacheNote)*cacheNote=note;
 return "PASS: compute result "+std::to_string(actual[1])+" matches CPU reference";
}
inline std::string smokeCompute(VkPhysicalDevice physical,uint32_t family,const std::string& cachePath={}){
 const Program all={{Op::Input},{Op::Constant,0xffffffffu},{Op::Add,0,1},{Op::Sub,2,1},{Op::Mul,3,1},{Op::And,4,1},{Op::Or,5,0},{Op::Xor,6,1}};
 const Program mixed={{Op::Input},{Op::Constant,3},{Op::Mul,0,1},{Op::Constant,0xD4AF3701},{Op::Xor,2,3}};
 std::string note;auto result=dispatchDiagnostic(physical,family,all,0x87654321u,cachePath,&note);if(result.rfind("PASS:",0)!=0)return result;
 result=dispatchDiagnostic(physical,family,mixed,7,cachePath);if(result.rfind("PASS:",0)!=0)return result;
 result=dispatchDiagnostic(physical,family,{{Op::Constant,42}},0,cachePath);if(result.rfind("PASS:",0)!=0)return result;
 return "PASS: 3 private IR compute dispatches match CPU reference; input and guard unchanged; pipeline cache: "+note;
}
}
