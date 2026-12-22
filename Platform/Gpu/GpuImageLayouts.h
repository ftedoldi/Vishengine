#pragma once

#include "Platform/Gpu/GpuImageRef.h"

#include <ankerl/unordered_dense.h>
#include <vulkan/vulkan_core.h>

#include <cstdint>

namespace VE::Gpu {

/// @brief Records the change of some levels of an image from a layout to another, after what was done with them in the first.
void RecordLayoutChange(VkCommandBuffer commandBuffer, const GpuImageRef& image, uint32_t firstLevel, uint32_t levels, VkImageLayout from, VkImageLayout to);

}

/// @brief The layout of every image as the commands recorded so far leave it: how its texels are arranged for what is done with them.
/// @see "Phase 2" in Docs/Vulkan.md.
class GpuImageLayouts {
public:
    /// @brief Records the change of an image to a layout, when it is in another.
    void Transition(VkCommandBuffer commandBuffer, const GpuImageRef& image, VkImageLayout layout);

    /// @brief Remembers where commands that were recorded without Transition() left an image.
    void Set(VkImage image, VkImageLayout layout);

    /// @brief Forgets an image that is destroyed, or that holds nothing that matters any more.
    void Forget(VkImage image);

#pragma region Getters

    /// @brief Undefined for an image that is not known.
    [[nodiscard]] VkImageLayout Get(VkImage image) const;

    /// @brief How many changes Transition() recorded.
    [[nodiscard]] uint64_t GetTransitionCount() const;

#pragma endregion

private:
    ankerl::unordered_dense::map<VkImage, VkImageLayout> _layouts{};

    uint64_t _transitionCount{0};
};
