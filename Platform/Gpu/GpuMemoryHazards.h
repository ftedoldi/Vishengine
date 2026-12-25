#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>

/**
 * \brief The barriers between the commands that write the memory of the GPU, buffers and the images of compute shaders, and
 *  the ones that read it. It does not tell a buffer from another. See Docs/Rendering.md.
 */
class GpuMemoryHazards {
public:
    /**
     * \brief Makes the commands recorded next, which read, wait for the ones that wrote.
     * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
     */
    void BeforeRead(VkCommandBuffer commandBuffer);

    /**
     * \brief Makes the commands recorded next, which write, wait for the ones that wrote and that read.
     * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
     */
    void BeforeWrite(VkCommandBuffer commandBuffer);

    /**
     * \brief Takes note that commands that read were recorded.
     */
    void AfterRead();

    /**
     * \brief Takes note that commands that write were recorded.
     */
    void AfterWrite();

    /**
     * \brief Tells whether commands that read have something to wait for.
     * \return Whether BeforeRead() would record a barrier.
     */
    [[nodiscard]] bool HasPendingWrites() const;

    /**
     * \brief Counts the barriers.
     * \return How many barriers were recorded until now.
     */
    [[nodiscard]] uint64_t GetBarrierCount() const;

private:
    void _recordBarrier(VkCommandBuffer commandBuffer);

    // Since the last barrier. They stay when a command buffer ends: the GPU may still be doing it when the next one is sent.
    bool _hasPendingWrites{false};

    bool _hasPendingReads{false};

    uint64_t _barrierCount{0};
};
