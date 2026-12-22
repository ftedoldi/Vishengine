#pragma once

#include <vulkan/vulkan_core.h>

namespace VE::Vulkan {

/// @brief The stages that first write an image of a window. A submission waits for the image before them, and its first barrier starts there.
constexpr VkPipelineStageFlags2 ImageFirstUseStages{VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT};

void RecordBarrier(VkCommandBuffer commandBuffer, const VkMemoryBarrier2& barrier);

void RecordBarrier(VkCommandBuffer commandBuffer, const VkImageMemoryBarrier2& barrier);

/// @brief What the copies before it wrote is there for the CPU when the GPU is done with the commands.
void RecordHostReadBarrier(VkCommandBuffer commandBuffer);

}
