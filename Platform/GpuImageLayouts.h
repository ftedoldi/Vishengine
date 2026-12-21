#pragma once

#include <ankerl/unordered_dense.h>
#include <vulkan/vulkan_core.h>

#include <cstdint>

namespace VE::Gpu {

// The layout in which the shaders read an image of colors, or one of depths.
[[nodiscard]] VkImageLayout ReadLayoutOf(bool isDepth);

// Records the change of some levels of an image from a layout to another: a barrier that waits for what the first layout is for.
void RecordLayoutChange(VkCommandBuffer commandBuffer, VkImage image, VkImageAspectFlags aspect, uint32_t firstLevel, uint32_t levels,
                        VkImageLayout from, VkImageLayout to);

}

// The layout of every image as the commands recorded so far leave it: how the GPU arranges its texels for what is done with them
// (drawing on it, sampling it, copying it). An image that is not known is in none. See "Phase 2" in Docs/Vulkan.md.
class GpuImageLayouts {
public:
    // Records the change of the levels of an image to a layout, when it is in another. Returns whether it was.
    bool Transition(VkCommandBuffer commandBuffer, VkImage image, VkImageAspectFlags aspect, uint32_t levels, VkImageLayout layout);

    // Where commands that were recorded without Transition() left an image.
    void Set(VkImage image, VkImageLayout layout);

    // Undefined for an image that is not known.
    [[nodiscard]] VkImageLayout Get(VkImage image) const;

    // The image is destroyed, or what it holds does not matter any more.
    void Forget(VkImage image);

private:
    ankerl::unordered_dense::map<VkImage, VkImageLayout> _layouts{};
};
