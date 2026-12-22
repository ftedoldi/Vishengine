#pragma once

#include "Platform/Gpu/GpuBindingLayout.h"
#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuRetirementQueue.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/GpuSamplerCache.h"
#include "Platform/Gpu/GpuSubmissions.h"
#include "Platform/Gpu/VulkanDevice.h"
#include "Platform/Gpu/VulkanInstance.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

class GpuCommands;
class GpuStagingMemory;

/**
 * \brief The GPU as the engine uses it: where its commands are recorded and sent, and what is done of them. It
 *  outlives all that is made with it. See "Phase 1" in Docs/Vulkan.md.
 */
class GpuDevice {
public:
    /**
     * \brief Makes the device. Throws when there is no GPU that can run the engine.
     * \param presentation Whether the device can show images in a window.
     */
    explicit GpuDevice(GpuPresentation presentation = GpuPresentation::None);

    ~GpuDevice();

    GpuDevice(const GpuDevice&) = delete("owns the Vulkan device");

    GpuDevice& operator=(const GpuDevice&) = delete("owns the Vulkan device");

    GpuDevice(GpuDevice&&) = delete("the objects made with it refer to it");

    GpuDevice& operator=(GpuDevice&&) = delete("the objects made with it refer to it");

#pragma region Commands

    /**
     * \brief Gives the recorder of what is asked of the GPU. Nothing is sent until it is submitted.
     * \return The recorder, valid while the device lives.
     */
    [[nodiscard]] GpuCommands& GetCommands();

    /**
     * \brief Gives the command buffer that the next submission sends, for what writes commands of its own in it.
     * \return The command buffer, valid until the next submission.
     */
    [[nodiscard]] VkCommandBuffer GetCommandBuffer();

    /**
     * \brief Sends what was recorded since the last time, and does not wait. The serial goes on also when nothing was
     *  recorded.
     * \param signalWhenDone Signalled when the commands are done, null for none.
     * \return The serial of what was sent.
     */
    uint64_t Submit(VkSemaphore signalWhenDone = VK_NULL_HANDLE);

    /**
     * \brief Makes the next submission wait for the image of a window, before it first writes it.
     * \param imageAvailable Signalled when the image can be written.
     */
    void WaitForImage(VkSemaphore imageAvailable);

    /**
     * \brief Sends what was recorded, and waits until the GPU has done everything.
     */
    void FlushAndWait();

    /**
     * \brief Sends what was recorded, and waits until the GPU and the display are done with everything. It never
     *  throws, so that a destructor can use it: a failure is logged.
     */
    void WaitIdle() noexcept;

#pragma endregion

#pragma region Serials

    /**
     * \brief Tells the serial that what is recorded now is sent with.
     * \return The serial. The commands are done when the completed serial is that or more.
     */
    [[nodiscard]] uint64_t GetCurrentSerial() const;

    /**
     * \brief Tells how far the GPU is.
     * \return The last serial whose commands are done.
     */
    [[nodiscard]] uint64_t GetCompletedSerial() const;

    /**
     * \brief Tells whether the GPU has done the commands of a serial.
     * \param serial The serial to ask about.
     * \return Whether its commands are done.
     */
    [[nodiscard]] bool IsComplete(uint64_t serial) const;

    /**
     * \brief Waits until the GPU has done the commands of a serial. If they are not sent yet, they are.
     * \param serial The serial to wait for, at most the current one.
     */
    void WaitFor(uint64_t serial);

#pragma endregion

#pragma region Frames

    /**
     * \brief Begins a frame. It waits for the GPU while VE::Gpu::FramesInFlight frames are not done yet.
     */
    void BeginFrame();

    /**
     * \brief Ends a frame: sends what was recorded, and does not wait.
     * \param signalWhenDone Signalled when the commands are done, null for none.
     * \return The serial of what was sent.
     */
    uint64_t EndFrame(VkSemaphore signalWhenDone = VK_NULL_HANDLE);

#pragma endregion

#pragma region Lifetime of objects

    /**
     * \brief Makes a number that tells an object from every other of the device.
     * \return A number that nothing made with this device had before, never 0.
     */
    [[nodiscard]] uint64_t MakeId();

    /**
     * \brief Destroys something when the commands recorded until now, which may use it, are done.
     * \param destroy Destroys it. It is called once, or never when the device is destroyed before.
     */
    void Retire(std::move_only_function<void()> destroy);

    /**
     * \brief Keeps the owner of something that the commands recorded until now may use, and destroys it when they are
     *  done.
     * \tparam Owner The type of the owner.
     * \param owner The owner to keep.
     */
    template<typename Owner>
    void KeepUntilDone(Owner owner);

    /**
     * \brief Destroys what was retired and is done. A frame does it when it begins.
     */
    void CollectGarbage();

#pragma endregion

#pragma region Getters

    /**
     * \brief Gives the sampler with some settings, the same one every time.
     * \param description How the sampler reads an image.
     * \return The sampler, valid while the device lives.
     */
    [[nodiscard]] GpuSampler GetSampler(const GpuSamplerDesc& description);

    /**
     * \brief Gives the one layout of every pipeline.
     * \return The layout, valid while the device lives.
     */
    [[nodiscard]] const GpuBindingLayout& GetBindingLayout() const;

    /**
     * \brief Gives the Vulkan instance.
     * \return The handle, valid while the device lives.
     */
    [[nodiscard]] VkInstance GetInstance() const;

    /**
     * \brief Gives the GPU as Vulkan lists it.
     * \return The handle, valid while the device lives.
     */
    [[nodiscard]] VkPhysicalDevice GetPhysicalDevice() const;

    /**
     * \brief Tells what the GPU is, and its limits.
     * \return The properties, valid while the device lives.
     */
    [[nodiscard]] const VkPhysicalDeviceProperties& GetProperties() const;

    /**
     * \brief Gives the Vulkan device.
     * \return The handle, valid while this object lives.
     */
    [[nodiscard]] VkDevice GetDevice() const;

    /**
     * \brief Gives the queue that the commands are sent to.
     * \return The handle, valid while the device lives.
     */
    [[nodiscard]] VkQueue GetQueue() const;

    /**
     * \brief Tells the family of the queue that the commands are sent to.
     * \return The number of the family.
     */
    [[nodiscard]] uint32_t GetQueueFamily() const;

    /**
     * \brief Gives the allocator of the memory of the buffers and of the images.
     * \return The allocator, valid while the device lives.
     */
    [[nodiscard]] VmaAllocator GetAllocator() const;

#pragma endregion

private:
    // In the order in which each needs the ones before: they are destroyed in the opposite one.
    VulkanInstance _instance;

    ChosenGpu _gpu;

    VE::Vulkan::Unique<VkDevice, VE::Vulkan::RootDeleter> _device;

    VE::Vulkan::UniqueAllocator _allocator;

    GpuBindingLayout _bindingLayout;

    GpuSamplerCache _samplers;

    GpuSubmissions _submissions;

    GpuRetirementQueue _retired{};

    // The serial of the last submission of each frame in flight.
    std::array<uint64_t, VE::Gpu::FramesInFlight> _frameSerials{};

    uint32_t _frameIndex{0};

    uint64_t _lastId{0};

    std::unique_ptr<GpuStagingMemory> _staging;

    std::unique_ptr<GpuCommands> _commands;
};

template<typename Owner>
void GpuDevice::KeepUntilDone(Owner owner) {
    // It is destroyed with the function that holds it.
    Retire([kept = std::move(owner)] {});
}
