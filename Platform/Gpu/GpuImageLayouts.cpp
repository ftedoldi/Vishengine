#include "GpuImageLayouts.h"

#include "Platform/Gpu/GpuConstants.h"

#include <vulkan/vulkan.h>

namespace {

// What a layout of an image is for: the stages that use the image in it, and what they do. A read-only layout has no writes.
struct LayoutScope {
    VkPipelineStageFlags2 Stages{};
    VkAccessFlags2 Writes{};
    VkAccessFlags2 Reads{};
};

constexpr VkPipelineStageFlags2 DepthTestStages{VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT};

constexpr VkPipelineStageFlags2 ShaderStages{VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT};

LayoutScope ScopeOf(const VkImageLayout layout) {
    switch (layout) {
        case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
            return {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT};
        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
            return {DepthTestStages, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT};
        case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
            return {ShaderStages, 0, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
            return {DepthTestStages | ShaderStages, 0, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
        case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
            return {VK_PIPELINE_STAGE_2_TRANSFER_BIT, 0, VK_ACCESS_2_TRANSFER_READ_BIT};
        case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
            return {VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, 0};
        case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
            // What presenting waits for is everything that was written.
            return {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, 0};
        case VK_IMAGE_LAYOUT_UNDEFINED:
            // Nothing is kept: what it follows is the acquire of an image of the window, which the submission waits for before these stages.
            return {VE::Gpu::ImageFirstUseStages, 0, 0};
        default:
            return {};
    }
}

}

namespace VE::Gpu {

VkImageLayout ReadLayoutOf(const bool isDepth) {
    return isDepth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

void RecordLayoutChange(const VkCommandBuffer commandBuffer, const VkImage image, const VkImageAspectFlags aspect, const uint32_t firstLevel,
                        const uint32_t levels, const VkImageLayout from, const VkImageLayout to) {
    const LayoutScope source{ScopeOf(from)};
    const LayoutScope destination{ScopeOf(to)};
    const VkImageMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = source.Stages,
        .srcAccessMask = source.Writes,
        .dstStageMask = destination.Stages,
        .dstAccessMask = destination.Writes | destination.Reads,
        .oldLayout = from,
        .newLayout = to,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {.aspectMask = aspect, .baseMipLevel = firstLevel, .levelCount = levels, .layerCount = 1},
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

}

bool GpuImageLayouts::Transition(const VkCommandBuffer commandBuffer, const VkImage image, const VkImageAspectFlags aspect, const uint32_t levels,
                                 const VkImageLayout layout) {
    const VkImageLayout current{Get(image)};
    if (current == layout) {
        return false;
    }
    VE::Gpu::RecordLayoutChange(commandBuffer, image, aspect, 0, levels, current, layout);
    _layouts[image] = layout;
    return true;
}

void GpuImageLayouts::Set(const VkImage image, const VkImageLayout layout) {
    _layouts[image] = layout;
}

VkImageLayout GpuImageLayouts::Get(const VkImage image) const {
    const auto found{_layouts.find(image)};
    return found != _layouts.end() ? found->second : VK_IMAGE_LAYOUT_UNDEFINED;
}

void GpuImageLayouts::Forget(const VkImage image) {
    _layouts.erase(image);
}
