#pragma once
#define VK_CHECK(x) do { \
    VkResult _r = (x); \
    if(_r != VK_SUCCESS){ \
        fprintf(stderr,"Vulkan error %d at %s:%d\n",_r,__FILE__,__LINE__); \
        exit(1); \
    } \
} while(0)

static uint32_t find_memory_type(VkPhysicalDevice pd, uint32_t typeBits,
    VkMemoryPropertyFlags props)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    for (uint32_t i = 0;i < mp.memoryTypeCount;++i)
        if ((typeBits & (1u << i)) &&
            (mp.memoryTypes[i].propertyFlags & props) == props)
            return i;
    throw std::runtime_error("No suitable memory type");
}


static void create_buffer(VkDevice device, VkPhysicalDevice pd,
    VkDeviceSize size, VkBufferUsageFlags usage,
    VkMemoryPropertyFlags props,
    VkBuffer& buf, VkDeviceMemory& mem)
{
    VkBufferCreateInfo bi{ VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
    bi.size = size;
    bi.usage = usage;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VK_CHECK(vkCreateBuffer(device, &bi, nullptr, &buf));

    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(device, buf, &mr);

    VkMemoryAllocateInfo ai{ VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = find_memory_type(pd, mr.memoryTypeBits, props);
    VK_CHECK(vkAllocateMemory(device, &ai, nullptr, &mem));
    VK_CHECK(vkBindBufferMemory(device, buf, mem, 0));
}

static void upload_buffer(VkDevice device, VkPhysicalDevice pd,
    VkCommandPool pool, VkQueue queue,
    VkBuffer dst, const void* data, VkDeviceSize size)
{
    // Staging
    VkBuffer   stgBuf;  VkDeviceMemory stgMem;
    create_buffer(device, pd, size,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        stgBuf, stgMem);
    void* ptr;
    vkMapMemory(device, stgMem, 0, size, 0, &ptr);
    memcpy(ptr, data, size);
    vkUnmapMemory(device, stgMem);

    // Copy
    VkCommandBufferAllocateInfo cai{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
    cai.commandPool = pool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cb;
    vkAllocateCommandBuffers(device, &cai, &cb);

    VkCommandBufferBeginInfo cbi{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cb, &cbi);
    VkBufferCopy region{ 0,0,size };
    vkCmdCopyBuffer(cb, stgBuf, dst, 1, &region);
    vkEndCommandBuffer(cb);

    VkSubmitInfo si{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cb;
    VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    vkQueueWaitIdle(queue);
    vkFreeCommandBuffers(device, pool, 1, &cb);
    vkDestroyBuffer(device, stgBuf, nullptr);
    vkFreeMemory(device, stgMem, nullptr);
}

static VkShaderModule create_shader(VkDevice dev,
    const uint32_t* spv, size_t byteSize)
{
    VkShaderModuleCreateInfo ci{ VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
    ci.codeSize = byteSize;
    ci.pCode = spv;
    VkShaderModule m;
    VK_CHECK(vkCreateShaderModule(dev, &ci, nullptr, &m));
    return m;
}

