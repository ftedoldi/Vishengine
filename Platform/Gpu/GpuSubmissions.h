#pragma once

#include "Platform/Gpu/VulkanHandles.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <vector>

/// @brief The queue of a device: the command buffers that are sent to it, and the count of them (the serials) that says what is done.
/// @see "Phase 1" in Docs/Vulkan.md.
class GpuSubmissions {
public:
    GpuSubmissions(VkDevice device, uint32_t queueFamily);

#pragma region Commands

    /// @brief The command buffer that the next Submit() sends, begun if it was not.
    [[nodiscard]] VkCommandBuffer GetCommandBuffer();

    /// @brief Sends what was recorded since the last time, and does not wait. Also with nothing recorded the serial goes on.
    /// @param signalWhenDone Signalled when the commands are done. Null for none.
    /// @return The serial of what was sent.
    uint64_t Submit(VkSemaphore signalWhenDone);

    /// @brief The next submission waits for this semaphore before it first writes an image of a window.
    void WaitForImage(VkSemaphore imageAvailable);

    /// @brief Uses again the command buffers that the GPU is done with.
    void Recycle(uint64_t completedSerial);

#pragma endregion

#pragma region Serials

    /// @brief The serial of what is recorded now.
    [[nodiscard]] uint64_t GetCurrentSerial() const;

    /// @brief The last serial that the GPU is done with.
    [[nodiscard]] uint64_t GetCompletedSerial() const;

    /// @brief Waits until the GPU is done with a serial.
    /// @pre It was sent.
    void WaitFor(uint64_t serial) const;

#pragma endregion

    [[nodiscard]] VkQueue GetQueue() const;

private:
    // A command buffer that was sent, and may be used again when the GPU is done with it.
    struct Sent {
        VkCommandBuffer CommandBuffer{};
        uint64_t Serial{};
    };

    // A command buffer that the GPU is done with, or a new one.
    [[nodiscard]] VkCommandBuffer _takeFree();

    VkDevice _device{};

    VkQueue _queue{};

    // Counts the submissions: its value is the serial of the last one that the GPU finished.
    VE::Vulkan::Unique<VkSemaphore> _timeline;

    VE::Vulkan::Unique<VkCommandPool> _pool;

    // The one being recorded: none until something asks for it, and none again when it is sent.
    VkCommandBuffer _open{};

    std::vector<VkCommandBuffer> _free{};

    // In the order of their serials.
    std::vector<Sent> _sent{};

    // What the next submission waits for: the images of windows that were taken since the last one.
    std::vector<VkSemaphoreSubmitInfo> _imageWaits{};

    uint64_t _nextSerial{1};
};
