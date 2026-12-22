#include "VulkanBarriers.h"

#include <vulkan/vulkan.h>

namespace VE::Vulkan {

void RecordBarrier(const VkCommandBuffer commandBuffer, const VkMemoryBarrier2& barrier) {
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

void RecordBarrier(const VkCommandBuffer commandBuffer, const VkImageMemoryBarrier2& barrier) {
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

void RecordHostReadBarrier(const VkCommandBuffer commandBuffer) {
    RecordBarrier(commandBuffer, VkMemoryBarrier2{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                                                  .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                                  .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                                  .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
                                                  .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT});
}

}
