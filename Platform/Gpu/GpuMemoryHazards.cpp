#include "GpuMemoryHazards.h"

#include "Platform/Gpu/VulkanBarriers.h"

#include <vulkan/vulkan.h>

namespace {

constexpr VkPipelineStageFlags2 WritingStages{VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT};

constexpr VkAccessFlags2 Writes{VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT};

// The stages of what is recorded as a read: the draws, and the source of a copy. A dispatch is recorded as a write.
constexpr VkPipelineStageFlags2 ReadingStages{VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                                               VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT |
                                               VK_PIPELINE_STAGE_2_TRANSFER_BIT};

constexpr VkAccessFlags2 DrawReads{VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_UNIFORM_READ_BIT | VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT |
                                    VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT};

}

void GpuMemoryHazards::BeforeRead(const VkCommandBuffer commandBuffer) {
    if (_hasPendingWrites) {
        _recordBarrier(commandBuffer);
    }
}

void GpuMemoryHazards::BeforeWrite(const VkCommandBuffer commandBuffer) {
    if (_hasPendingWrites || _hasPendingReads) {
        _recordBarrier(commandBuffer);
    }
}

void GpuMemoryHazards::AfterRead() {
    _hasPendingReads = true;
}

void GpuMemoryHazards::AfterWrite() {
    _hasPendingWrites = true;
}

bool GpuMemoryHazards::HasPendingWrites() const {
    return _hasPendingWrites;
}

uint64_t GpuMemoryHazards::GetBarrierCount() const {
    return _barrierCount;
}

void GpuMemoryHazards::_recordBarrier(const VkCommandBuffer commandBuffer) {
    // What comes after may use the memory in any way: everything waits.
    VE::Vulkan::RecordBarrier(commandBuffer, VkMemoryBarrier2{
                                                 .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                                                 .srcStageMask = (_hasPendingWrites ? WritingStages : 0) | (_hasPendingReads ? ReadingStages : 0),
                                                 .srcAccessMask = (_hasPendingWrites ? Writes : 0) | (_hasPendingReads ? DrawReads : 0),
                                                 .dstStageMask = WritingStages | ReadingStages,
                                                 .dstAccessMask = Writes | DrawReads | VK_ACCESS_2_TRANSFER_READ_BIT,
                                             });
    ++_barrierCount;
    _hasPendingWrites = false;
    _hasPendingReads = false;
}
