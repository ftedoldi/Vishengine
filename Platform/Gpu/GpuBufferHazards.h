#pragma once

#include "Platform/Gpu/VulkanForward.h"

#include <cstdint>

/// @brief The barriers between the commands that write buffers and the ones that read them. It does not tell a buffer from another.
/// @see "Phase 1" and "Review" in Docs/Vulkan.md.
class GpuBufferHazards {
public:
    /// @brief Before commands that read buffers: they wait for what wrote them.
    void BeforeRead(VkCommandBuffer commandBuffer);

    /// @brief Before commands that write buffers: they wait for what wrote and for what read them.
    void BeforeWrite(VkCommandBuffer commandBuffer);

    void AfterRead();

    void AfterWrite();

    /// @brief Whether BeforeRead() would record a barrier.
    [[nodiscard]] bool HasPendingWrites() const;

    /// @brief How many barriers were recorded.
    [[nodiscard]] uint64_t GetBarrierCount() const;

private:
    void _recordBarrier(VkCommandBuffer commandBuffer);

    // Since the last barrier. They stay when a command buffer ends: the GPU may still be doing it when the next one is sent.
    bool _hasPendingWrites{false};

    bool _hasPendingReads{false};

    uint64_t _barrierCount{0};
};
