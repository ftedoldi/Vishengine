#pragma once

#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <span>

/**
 * \brief What the shaders of every pipeline find, and where: the resources at the numbers of Bindings.h, and 128 bytes
 *  of push constants.
 */
class GpuBindingLayout {
public:
    /**
     * \brief Makes the layout.
     * \param device The Vulkan device. It outlives the layout.
     */
    explicit GpuBindingLayout(VkDevice device);

    /**
     * \brief Records the resources that the next draws or dispatches find.
     * \param commandBuffer The command buffer to record in.
     * \param kind Whether the resources are for draws or for dispatches.
     * \param writes The resources, each with the number at which the shaders find it.
     */
    void Push(VkCommandBuffer commandBuffer, GpuPipelineKind kind, std::span<const VkWriteDescriptorSet> writes) const;

    /**
     * \brief Records the push constants of the next draws and dispatches.
     * \param commandBuffer The command buffer to record in.
     * \param bytes The values: at most VE::PushConstants::MaxBytes, and a multiple of 4.
     */
    void PushConstants(VkCommandBuffer commandBuffer, std::span<const std::byte> bytes) const;

    /**
     * \brief Gives the layout that every pipeline is made with.
     * \return The handle, valid while this object lives.
     */
    [[nodiscard]] VkPipelineLayout GetPipelineLayout() const;

private:
    VE::Vulkan::Unique<VkDescriptorSetLayout> _setLayout;

    VE::Vulkan::Unique<VkPipelineLayout> _pipelineLayout;

    // A function of an extension.
    PFN_vkCmdPushDescriptorSetKHR _pushDescriptorSet{};
};
