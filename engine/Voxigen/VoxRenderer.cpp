#include "include/VoxRenderer.hpp"

#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>

namespace voxigen
{
    static void check(VkResult result, const char *what)
    {
        if (result != VK_SUCCESS)
            throw std::runtime_error(std::string(what) + " failed with VkResult " + std::to_string(result));
    }

    VoxRenderer::VoxRenderer(VkPhysicalDevice physicalDevice, VkDevice device,
                             VkDescriptorSetLayout setLayout, const VoxDag &world)
        : m_device{device}, m_levels{world.levels()}
    {
        const std::vector<uint32_t> words = world.flatten();
        const VkDeviceSize size = words.size() * sizeof(uint32_t);

        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(physicalDevice, &properties);
        if (size > properties.limits.maxStorageBufferRange)
            throw std::runtime_error("The voxel world is too large for one storage buffer on this GPU.");

        VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bufferInfo.size = size;
        bufferInfo.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateBuffer(m_device, &bufferInfo, nullptr, &m_buffer), "Create voxel buffer");

        // Phones share memory between CPU and GPU, so there is no staging copy.
        VkMemoryRequirements needs{};
        vkGetBufferMemoryRequirements(m_device, m_buffer, &needs);
        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memory);
        const VkMemoryPropertyFlags wanted =
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        uint32_t type = memory.memoryTypeCount;
        for (uint32_t i = 0; i < memory.memoryTypeCount && type == memory.memoryTypeCount; ++i)
            if ((needs.memoryTypeBits >> i & 1u) && (memory.memoryTypes[i].propertyFlags & wanted) == wanted)
                type = i;
        if (type == memory.memoryTypeCount)
            throw std::runtime_error("No CPU-visible memory for the voxel buffer.");

        VkMemoryAllocateInfo allocateInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        allocateInfo.allocationSize = needs.size;
        allocateInfo.memoryTypeIndex = type;
        check(vkAllocateMemory(m_device, &allocateInfo, nullptr, &m_memory), "Allocate voxel memory");
        check(vkBindBufferMemory(m_device, m_buffer, m_memory, 0), "Bind voxel memory");
        void *mapped{nullptr};
        check(vkMapMemory(m_device, m_memory, 0, VK_WHOLE_SIZE, 0, &mapped), "Map voxel memory");
        std::memcpy(mapped, words.data(), size);
        vkUnmapMemory(m_device, m_memory);

        VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;
        check(vkCreateDescriptorPool(m_device, &poolInfo, nullptr, &m_pool), "Create voxel descriptor pool");

        VkDescriptorSetAllocateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        setInfo.descriptorPool = m_pool;
        setInfo.descriptorSetCount = 1;
        setInfo.pSetLayouts = &setLayout;
        check(vkAllocateDescriptorSets(m_device, &setInfo, &m_set), "Allocate voxel descriptor set");

        VkDescriptorBufferInfo bufferRange{m_buffer, 0, VK_WHOLE_SIZE};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = m_set;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo = &bufferRange;
        vkUpdateDescriptorSets(m_device, 1, &write, 0, nullptr);
    }

    void VoxRenderer::bind(VkCommandBuffer commandBuffer, VkPipelineLayout layout, VkExtent2D extent)
    {
        const double seconds =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - m_start).count();
        PushConstants constants{static_cast<float>(extent.width), static_cast<float>(extent.height),
                                static_cast<float>(std::fmod(0.785 + seconds * 0.4, 6.283185307179586)), m_levels};
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout,
                                0, 1, &m_set, 0, nullptr);
        vkCmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_FRAGMENT_BIT,
                           0, sizeof(constants), &constants);
    }

    void VoxRenderer::destroy()
    {
        vkDestroyDescriptorPool(m_device, m_pool, nullptr); // Frees the set as well
        vkDestroyBuffer(m_device, m_buffer, nullptr);
        vkFreeMemory(m_device, m_memory, nullptr);
        m_pool = VK_NULL_HANDLE;
        m_buffer = VK_NULL_HANDLE;
        m_memory = VK_NULL_HANDLE;
    }
}
