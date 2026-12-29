/**
 * @file VoxRenderer.hpp
 * @brief Draws a VoxDag by walking it directly in a fragment shader.
 *
 * There are no triangles for the voxels and no depth buffer: one screen-filling
 * triangle runs voxel.frag, which follows a ray through the tree for each pixel.
 */
#pragma once

#include <chrono>
#include <vulkan/vulkan.h>

#include "VoxDag.hpp"

namespace voxigen
{
    class VoxRenderer
    {
    public:
        struct PushConstants
        {
            float width;
            float height;
            float angle;
            uint32_t levels;
        };

        VoxRenderer(VkPhysicalDevice physicalDevice, VkDevice device,
                    VkDescriptorSetLayout setLayout, const VoxDag &world);
        VoxRenderer(const VoxRenderer &) = delete;
        VoxRenderer &operator=(const VoxRenderer &) = delete;

        /// Call once per frame, after the pipeline is bound and before the draw.
        void bind(VkCommandBuffer commandBuffer, VkPipelineLayout layout, VkExtent2D extent);

        /// Must run while the device still exists and is idle.
        void destroy();

    private:
        VkDevice m_device{VK_NULL_HANDLE};
        VkBuffer m_buffer{VK_NULL_HANDLE};
        VkDeviceMemory m_memory{VK_NULL_HANDLE};
        VkDescriptorPool m_pool{VK_NULL_HANDLE};
        VkDescriptorSet m_set{VK_NULL_HANDLE};
        uint32_t m_levels{0};
        std::chrono::steady_clock::time_point m_start{std::chrono::steady_clock::now()};
    };
}
