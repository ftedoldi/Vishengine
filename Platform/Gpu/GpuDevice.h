#pragma once

#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuSampler.h"

#include <vulkan/vulkan_core.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

struct VmaAllocator_T;

class GpuCommands;
class GpuStagingMemory;

// The GPU as the engine uses it: the driver, the device, the queue, the memory, the command buffer that is sent next, and the count of
// what was sent (the serials), by which what may still be in use is destroyed late. It outlives every object made with it. See "Phase 1"
// in Docs/Vulkan.md.
class GpuDevice {
public:
    // canPresent: the device must be able to show images in a window (GLFW must be initialized). Throws when there is no GPU that can run
    // the engine.
    explicit GpuDevice(bool canPresent = false);

    ~GpuDevice();

    GpuDevice(const GpuDevice&) = delete("owns the Vulkan device");

    GpuDevice& operator=(const GpuDevice&) = delete("owns the Vulkan device");

    GpuDevice(GpuDevice&&) = delete("the objects made with it refer to it");

    GpuDevice& operator=(GpuDevice&&) = delete("the objects made with it refer to it");

#pragma region Commands

    // Where what is asked of the GPU is recorded. Nothing is sent until Submit().
    [[nodiscard]] GpuCommands& GetCommands();

    // The command buffer that the next Submit() sends, begun if it was not: for what writes commands in it (GpuCommands, a timer).
    [[nodiscard]] VkCommandBuffer GetCommandBuffer();

    // Sends what was recorded since the last time. Does not wait. Returns its serial. Also with nothing recorded: the serial goes on.
    // signalWhenDone: a semaphore that presenting an image waits for, signalled when the commands are done.
    uint64_t Submit(VkSemaphore signalWhenDone = VK_NULL_HANDLE);

    // The next submission, whichever it is, waits for this semaphore before it first writes an image of a window. A swapchain gives it
    // when it takes an image: it is signalled when the display has let go of the image.
    void WaitForImage(VkSemaphore imageAvailable);

    // Sends what was recorded and waits until the GPU has done everything.
    void FlushAndWait();

    // Sends what was recorded and waits until the GPU does nothing, not even showing an image, which no serial counts: for what is destroyed
    // at once. Does not throw, as it is for destructors: a failure (a lost device) is logged.
    void WaitIdle() noexcept;

#pragma endregion

#pragma region Time

    // The serial of what is recorded now: it is done when GetCompletedSerial() is that or more.
    [[nodiscard]] uint64_t GetCurrentSerial() const;

    [[nodiscard]] uint64_t GetCompletedSerial() const;

    [[nodiscard]] bool IsComplete(uint64_t serial) const;

    // Waits until the GPU has done the commands of a serial. If they are not sent yet, they are.
    void WaitFor(uint64_t serial);

#pragma endregion

#pragma region Frames

    // At the start of a frame: waits until the GPU is done with the frame that came two before, so that the CPU is not more than two
    // frames ahead, and frees what was retired and is done.
    void BeginFrame();

    // At the end of a frame: Submit(), and the frame is remembered for BeginFrame().
    uint64_t EndFrame(VkSemaphore signalWhenDone = VK_NULL_HANDLE);

#pragma endregion

    // The sampler with these settings: made the first time, and kept until the device is destroyed.
    [[nodiscard]] GpuSampler GetSampler(const GpuSamplerDesc& description);

    // A number that nothing made with this device had before. It tells an object from one that was destroyed: a handle can come back.
    [[nodiscard]] uint64_t MakeId();

    // Destroys something when the commands recorded until now are done: it may be in use until then.
    void Retire(std::move_only_function<void()> destroy);

    // Destroys what was retired and is done. BeginFrame() does it.
    void CollectGarbage();

#pragma region Getters

    [[nodiscard]] VkInstance GetInstance() const;

    [[nodiscard]] VkPhysicalDevice GetPhysicalDevice() const;

    [[nodiscard]] VkDevice GetDevice() const;

    [[nodiscard]] VkQueue GetQueue() const;

    [[nodiscard]] uint32_t GetQueueFamily() const;

    [[nodiscard]] VmaAllocator_T* GetAllocator() const;

    [[nodiscard]] const VkPhysicalDeviceProperties& GetProperties() const;

    // The one layout of every pipeline: the bindings of Bindings.h as a push descriptor set, and 128 bytes of push constants.
    [[nodiscard]] VkPipelineLayout GetPipelineLayout() const;

    // The function of the extension that gives the shaders their resources in the command buffer.
    [[nodiscard]] PFN_vkCmdPushDescriptorSetKHR GetPushDescriptorFunction() const;

#pragma endregion

private:
    struct Retired {
        uint64_t Serial{};
        std::move_only_function<void()> Destroy{};
    };

    // A command buffer that was sent, and may be used again when the GPU is done with it.
    struct SentCommandBuffer {
        VkCommandBuffer CommandBuffer{};
        uint64_t Serial{};
    };

    // A command buffer that the GPU is done with, or a new one.
    [[nodiscard]] VkCommandBuffer _acquireCommandBuffer();

    VkInstance _instance{};

    VkDebugUtilsMessengerEXT _messenger{};

    VkPhysicalDevice _physicalDevice{};

    VkPhysicalDeviceProperties _properties{};

    uint32_t _queueFamily{};

    VkDevice _device{};

    VkQueue _queue{};

    VmaAllocator_T* _allocator{};

    // Counts the submissions: its value is the serial of the last one that the GPU finished.
    VkSemaphore _timeline{};

    VkCommandPool _commandPool{};

    // The one being recorded: none until something asks for it, and none again when it is sent.
    VkCommandBuffer _openCommandBuffer{};

    std::vector<VkCommandBuffer> _freeCommandBuffers{};

    std::vector<SentCommandBuffer> _sentCommandBuffers{};

    std::vector<std::pair<GpuSamplerDesc, GpuSampler>> _samplers{};

    VkDescriptorSetLayout _descriptorSetLayout{};

    VkPipelineLayout _pipelineLayout{};

    PFN_vkCmdPushDescriptorSetKHR _pushDescriptorFunction{};

    // What the next submission waits for: the images of windows that were taken since the last one.
    std::vector<VkSemaphoreSubmitInfo> _imageWaits{};

    // The serial of the next submission.
    uint64_t _nextSerial{1};

    uint64_t _lastId{0};

    // The serial of the last submission of each frame in flight.
    std::array<uint64_t, VE::Gpu::FramesInFlight> _frameSerials{};

    uint32_t _frameIndex{0};

    std::vector<Retired> _retired{};

    // The last two: they use everything above, and are destroyed before it. The recorder copies through the staging memory.
    std::unique_ptr<GpuStagingMemory> _staging{};

    std::unique_ptr<GpuCommands> _commands{};
};
