#pragma once

#include "Platform/Gpu/VulkanHandles.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <vector>

/**
 * \brief The queue of a device: the command buffers that are sent to it, and the count of them (the serials) that says
 *  what is done. See "Phase 1" in Docs/Vulkan.md.
 */
class GpuSubmissions {
public:
    /**
     * \brief Makes the submissions to the queue of a device.
     * \param device The Vulkan device. It outlives the submissions.
     * \param queueFamily The family of the queue, one that the device was made with.
     */
    GpuSubmissions(VkDevice device, uint32_t queueFamily);

#pragma region Commands

    /**
     * \brief Gives the command buffer that the next submission sends, ready to be recorded.
     * \return The command buffer, valid until the next submission.
     */
    [[nodiscard]] VkCommandBuffer GetCommandBuffer();

    /**
     * \brief Sends what was recorded since the last time, and does not wait. The serial goes on also when nothing was
     *  recorded.
     * \param signalWhenDone Signalled when the commands are done, null for none.
     * \return The serial of what was sent.
     */
    uint64_t Submit(VkSemaphore signalWhenDone);

    /**
     * \brief Makes the next submission wait for the image of a window, before it first writes it.
     * \param imageAvailable Signalled when the image can be written.
     */
    void WaitForImage(VkSemaphore imageAvailable);

    /**
     * \brief Uses again the command buffers that the GPU is done with.
     * \param completedSerial The last serial whose commands are done.
     */
    void Recycle(uint64_t completedSerial);

#pragma endregion

#pragma region Serials

    /**
     * \brief Tells the serial that what is recorded now is sent with.
     * \return The serial.
     */
    [[nodiscard]] uint64_t GetCurrentSerial() const;

    /**
     * \brief Tells how far the GPU is.
     * \return The last serial whose commands are done.
     */
    [[nodiscard]] uint64_t GetCompletedSerial() const;

    /**
     * \brief Waits until the GPU has done the commands of a serial.
     * \param serial The serial to wait for. It must have been sent.
     */
    void WaitFor(uint64_t serial) const;

#pragma endregion

    /**
     * \brief Gives the queue that the commands are sent to.
     * \return The handle, valid while the device lives.
     */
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
