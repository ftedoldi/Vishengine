#pragma once

#include <vulkan/vulkan_core.h>

namespace VE::Vulkan {

/**
 * \brief The stages that first write an image of a window. A submission waits for the image before them, and its first
 *  barrier starts there.
 */
constexpr VkPipelineStageFlags2 ImageFirstUseStages{VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT};

/**
 * \brief Records what the commands recorded next wait for.
 * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
 * \param barrier What waits, and for what.
 */
void RecordBarrier(VkCommandBuffer commandBuffer, const VkMemoryBarrier2& barrier);

/**
 * \brief Records what the commands recorded next wait for before they use an image, and the change of its layout.
 * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
 * \param barrier What waits, for what, and the layouts of the image.
 */
void RecordBarrier(VkCommandBuffer commandBuffer, const VkImageMemoryBarrier2& barrier);

/**
 * \brief Makes what the copies recorded before wrote readable by the CPU, when the GPU is done with the commands.
 * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
 */
void RecordHostReadBarrier(VkCommandBuffer commandBuffer);

}
