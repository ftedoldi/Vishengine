#pragma once

#include "Platform/Gpu/VulkanHandles.h"

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <span>

enum class GpuPipelineKind : uint8_t;

/// @brief What the shaders of every pipeline find, and where: the resources at the numbers of Bindings.h, and 128 bytes of push constants.
class GpuBindingLayout {
public:
    explicit GpuBindingLayout(VkDevice device);

    /// @brief Records the resources that the next draws or dispatches find at the numbers in writes.
    void Push(VkCommandBuffer commandBuffer, GpuPipelineKind kind, std::span<const VkWriteDescriptorSet> writes) const;

    /// @brief Records the push constants of the next draws and dispatches.
    void PushConstants(VkCommandBuffer commandBuffer, std::span<const std::byte> bytes) const;

    [[nodiscard]] VkPipelineLayout GetPipelineLayout() const;

private:
    VE::Vulkan::Unique<VkDescriptorSetLayout> _setLayout;

    VE::Vulkan::Unique<VkPipelineLayout> _pipelineLayout;

    // A function of an extension.
    PFN_vkCmdPushDescriptorSetKHR _pushDescriptorSet{};
};
