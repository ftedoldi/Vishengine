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

/// @brief The GPU as the engine uses it: where its commands are recorded and sent, and what is done of them. It outlives all that is made with it.
/// @see "Phase 1" in Docs/Vulkan.md.
class GpuDevice {
public:
    /// @brief Throws when there is no GPU that can run the engine.
    explicit GpuDevice(GpuPresentation presentation = GpuPresentation::None);

    ~GpuDevice();

    GpuDevice(const GpuDevice&) = delete("owns the Vulkan device");

    GpuDevice& operator=(const GpuDevice&) = delete("owns the Vulkan device");

    GpuDevice(GpuDevice&&) = delete("the objects made with it refer to it");

    GpuDevice& operator=(GpuDevice&&) = delete("the objects made with it refer to it");

#pragma region Commands

    /// @brief Where what is asked of the GPU is recorded. Nothing is sent until Submit().
    [[nodiscard]] GpuCommands& GetCommands();

    /// @brief The command buffer that the next Submit() sends: for what writes commands of its own in it.
    [[nodiscard]] VkCommandBuffer GetCommandBuffer();

    /// @brief Sends what was recorded since the last time, and does not wait. Also with nothing recorded the serial goes on.
    /// @param signalWhenDone Signalled when the commands are done. Null for none.
    /// @return The serial of what was sent.
    uint64_t Submit(VkSemaphore signalWhenDone = VK_NULL_HANDLE);

    /// @brief The next submission waits for this semaphore before it first writes an image of a window.
    void WaitForImage(VkSemaphore imageAvailable);

    /// @brief Sends what was recorded and waits until the GPU has done everything.
    void FlushAndWait();

    /// @brief The same, and the display is done with the images too: for a destructor. It does not throw: a failure is logged.
    void WaitIdle() noexcept;

#pragma endregion

#pragma region Serials

    /// @brief The serial of what is recorded now: it is done when GetCompletedSerial() is that or more.
    [[nodiscard]] uint64_t GetCurrentSerial() const;

    [[nodiscard]] uint64_t GetCompletedSerial() const;

    [[nodiscard]] bool IsComplete(uint64_t serial) const;

    /// @brief Waits until the GPU has done the commands of a serial. If they are not sent yet, they are.
    void WaitFor(uint64_t serial);

#pragma endregion

#pragma region Frames

    /// @brief At the start of a frame.
    /// @note Waits for the GPU when the CPU is more than VE::Gpu::FramesInFlight frames ahead.
    void BeginFrame();

    /// @brief At the end of a frame: sends it. See Submit().
    uint64_t EndFrame(VkSemaphore signalWhenDone = VK_NULL_HANDLE);

#pragma endregion

#pragma region Lifetime of objects

    /// @brief A number that nothing made with this device had before.
    [[nodiscard]] uint64_t MakeId();

    /// @brief Calls destroy when the commands recorded until now are done: they may use what it destroys.
    void Retire(std::move_only_function<void()> destroy);

    /// @brief Keeps an owner of something that the commands recorded until now may use, and destroys it when they are done.
    template<typename Owner>
    void KeepUntilDone(Owner owner);

    /// @brief Destroys what was retired and is done. BeginFrame() does it.
    void CollectGarbage();

#pragma endregion

#pragma region Getters

    /// @brief The sampler with these settings: made the first time, and kept for as long as the device lives.
    [[nodiscard]] GpuSampler GetSampler(const GpuSamplerDesc& description);

    /// @brief The one layout of every pipeline.
    [[nodiscard]] const GpuBindingLayout& GetBindingLayout() const;

    [[nodiscard]] VkInstance GetInstance() const;

    [[nodiscard]] VkPhysicalDevice GetPhysicalDevice() const;

    [[nodiscard]] const VkPhysicalDeviceProperties& GetProperties() const;

    [[nodiscard]] VkDevice GetDevice() const;

    [[nodiscard]] VkQueue GetQueue() const;

    [[nodiscard]] uint32_t GetQueueFamily() const;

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
