#pragma once
#include <vulkan/vulkan.h>
#include <string>
#include <cstdint>
#include <cstring>
// Transfer-only smoke test. No guest commands or rendering.
inline std::string smokeVulkan(VkPhysicalDevice physical, uint32_t family){
 struct Resources {
  VkImage image=VK_NULL_HANDLE; VkDeviceMemory imageMemory=VK_NULL_HANDLE; VkDevice device=VK_NULL_HANDLE; VkBuffer buffer=VK_NULL_HANDLE; VkDeviceMemory memory=VK_NULL_HANDLE; VkCommandPool pool=VK_NULL_HANDLE; VkFence fence=VK_NULL_HANDLE; bool submitted=false;
  ~Resources(){if(!device)return; if(submitted)vkDeviceWaitIdle(device); if(fence)vkDestroyFence(device,fence,nullptr); if(pool)vkDestroyCommandPool(device,pool,nullptr); if(image)vkDestroyImage(device,image,nullptr); if(imageMemory)vkFreeMemory(device,imageMemory,nullptr); if(buffer)vkDestroyBuffer(device,buffer,nullptr); if(memory)vkFreeMemory(device,memory,nullptr); vkDestroyDevice(device,nullptr);}
 } r;
 auto fail=[](const char* stage,VkResult code){return std::string(stage)+" failed ("+std::to_string(code)+")";};
 float priority=1.f; VkDeviceQueueCreateInfo qi{}; qi.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO; qi.queueFamilyIndex=family; qi.queueCount=1; qi.pQueuePriorities=&priority;
 VkDeviceCreateInfo di{}; di.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO; di.queueCreateInfoCount=1; di.pQueueCreateInfos=&qi;
 VkResult v=vkCreateDevice(physical,&di,nullptr,&r.device); if(v!=VK_SUCCESS)return fail("Logical device",v);
 VkQueue queue=VK_NULL_HANDLE; vkGetDeviceQueue(r.device,family,0,&queue); if(!queue)return "No logical queue";
 constexpr VkDeviceSize bytes=256; constexpr uint32_t pattern=0xD4AF3701u;
 VkBufferCreateInfo bi{}; bi.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; bi.size=bytes; bi.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT; bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
 v=vkCreateBuffer(r.device,&bi,nullptr,&r.buffer); if(v!=VK_SUCCESS)return fail("Buffer",v);
 VkMemoryRequirements req{}; vkGetBufferMemoryRequirements(r.device,r.buffer,&req); VkPhysicalDeviceMemoryProperties mp{}; vkGetPhysicalDeviceMemoryProperties(physical,&mp);
 uint32_t type=UINT32_MAX; for(uint32_t i=0;i<mp.memoryTypeCount;i++)if((req.memoryTypeBits&(1u<<i))&&(mp.memoryTypes[i].propertyFlags&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)){type=i;break;}
 if(type==UINT32_MAX)return "No host-visible buffer memory";
 VkMemoryAllocateInfo ai{}; ai.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize=req.size; ai.memoryTypeIndex=type;
 v=vkAllocateMemory(r.device,&ai,nullptr,&r.memory); if(v!=VK_SUCCESS)return fail("Memory allocation",v);
 v=vkBindBufferMemory(r.device,r.buffer,r.memory,0); if(v!=VK_SUCCESS)return fail("Buffer binding",v);
 VkImageFormatProperties fp{};
 v=vkGetPhysicalDeviceImageFormatProperties(physical,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,0,&fp);
 if(v!=VK_SUCCESS)return fail("RGBA image format",v);
 VkImageCreateInfo ii{}; ii.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO; ii.imageType=VK_IMAGE_TYPE_2D; ii.format=VK_FORMAT_R8G8B8A8_UNORM; ii.extent={4,4,1}; ii.mipLevels=1; ii.arrayLayers=1; ii.samples=VK_SAMPLE_COUNT_1_BIT; ii.tiling=VK_IMAGE_TILING_OPTIMAL; ii.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT; ii.sharingMode=VK_SHARING_MODE_EXCLUSIVE; ii.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
 v=vkCreateImage(r.device,&ii,nullptr,&r.image); if(v!=VK_SUCCESS)return fail("Image creation",v);
 VkMemoryRequirements ir{}; vkGetImageMemoryRequirements(r.device,r.image,&ir); uint32_t it=UINT32_MAX;
 for(uint32_t i=0;i<mp.memoryTypeCount;i++)if(ir.memoryTypeBits&(1u<<i)){if(it==UINT32_MAX)it=i; if(mp.memoryTypes[i].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT){it=i;break;}}
 if(it==UINT32_MAX)return "No image memory type";
 ai.allocationSize=ir.size; ai.memoryTypeIndex=it; v=vkAllocateMemory(r.device,&ai,nullptr,&r.imageMemory); if(v!=VK_SUCCESS)return fail("Image memory",v);
 v=vkBindImageMemory(r.device,r.image,r.imageMemory,0); if(v!=VK_SUCCESS)return fail("Image binding",v);
 VkCommandPoolCreateInfo pi{}; pi.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO; pi.queueFamilyIndex=family;
 v=vkCreateCommandPool(r.device,&pi,nullptr,&r.pool); if(v!=VK_SUCCESS)return fail("Command pool",v);
 VkCommandBufferAllocateInfo ca{}; ca.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO; ca.commandPool=r.pool; ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY; ca.commandBufferCount=1;
 VkCommandBuffer cmd=VK_NULL_HANDLE; v=vkAllocateCommandBuffers(r.device,&ca,&cmd); if(v!=VK_SUCCESS)return fail("Command allocation",v);
 VkCommandBufferBeginInfo begin{}; begin.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO; begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
 v=vkBeginCommandBuffer(cmd,&begin); if(v!=VK_SUCCESS)return fail("Command begin",v);
 vkCmdFillBuffer(cmd,r.buffer,64,bytes-64,pattern);
 VkImageMemoryBarrier ib{}; ib.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER; ib.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED; ib.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; ib.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED; ib.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED; ib.image=r.image; ib.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}; ib.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&ib);
 VkClearColorValue color{}; color.float32[0]=1.f; color.float32[1]=0.f; color.float32[2]=1.f; color.float32[3]=1.f;
 vkCmdClearColorImage(cmd,r.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&color,1,&ib.subresourceRange);
 ib.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; ib.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL; ib.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; ib.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&ib);
 VkBufferImageCopy copy{}; copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}; copy.imageExtent={4,4,1};
 vkCmdCopyImageToBuffer(cmd,r.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,r.buffer,1,&copy);
 VkMemoryBarrier barrier{}; barrier.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER; barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,nullptr,0,nullptr);
 v=vkEndCommandBuffer(cmd); if(v!=VK_SUCCESS)return fail("Command end",v);
 VkFenceCreateInfo fi{}; fi.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO; v=vkCreateFence(r.device,&fi,nullptr,&r.fence); if(v!=VK_SUCCESS)return fail("Fence",v);
 VkSubmitInfo si{}; si.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO; si.commandBufferCount=1; si.pCommandBuffers=&cmd;
 v=vkQueueSubmit(queue,1,&si,r.fence); if(v!=VK_SUCCESS)return fail("Queue submit",v); r.submitted=true;
 v=vkWaitForFences(r.device,1,&r.fence,VK_TRUE,5000000000ULL); if(v!=VK_SUCCESS)return fail("Fence wait",v); r.submitted=false;
 void* mapped=nullptr; v=vkMapMemory(r.device,r.memory,0,VK_WHOLE_SIZE,0,&mapped); if(v!=VK_SUCCESS)return fail("Map memory",v);
 if(!(mp.memoryTypes[type].propertyFlags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){VkMappedMemoryRange range{}; range.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE; range.memory=r.memory; range.size=VK_WHOLE_SIZE; v=vkInvalidateMappedMemoryRanges(r.device,1,&range); if(v!=VK_SUCCESS){vkUnmapMemory(r.device,r.memory);return fail("Memory invalidate",v);}}
 bool match=true; for(size_t i=0;i<bytes;i+=4){uint32_t value; std::memcpy(&value,static_cast<const unsigned char*>(mapped)+i,4); if(value!=(i<64?0xFFFF00FFu:pattern)){match=false;break;}}
 vkUnmapMemory(r.device,r.memory); return match?"PASS: logical device, GPU fill, RGBA image clear/copy and pixel readback":"FAIL: GPU readback mismatch";
}
