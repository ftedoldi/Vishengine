#include "GpuDevice.h"

#include "Core/Log.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuStagingMemory.h"

#include <vulkan/vulkan.h>

#include <exception>
#include <utility>

GpuDevice::GpuDevice(const GpuPresentation presentation)
    : _instance{presentation},
      _gpu{VE::Vulkan::ChooseGpu(_instance.GetHandle(), presentation)},
      _device{VE::Vulkan::MakeDevice(_gpu, presentation)},
      _allocator{VE::Vulkan::MakeAllocator(_instance.GetHandle(), _gpu.Handle, _device.get())},
      _bindingLayout{_device.get()},
      _samplers{_device.get()},
      _submissions{_device.get(), _gpu.QueueFamily},
      _staging{std::make_unique<GpuStagingMemory>(*this)},
      _commands{std::make_unique<GpuCommands>(*this, *_staging)} {
    const uint32_t version{_gpu.Properties.apiVersion};
    Log::Info("Vulkan {}.{}.{} on {}{}", VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version), VK_API_VERSION_PATCH(version), _gpu.Properties.deviceName,
              _instance.HasValidation() ? ", with validation" : "");
}

GpuDevice::~GpuDevice() {
    // What is destroyed after this, the members, is not used by the GPU any more.
    vkDeviceWaitIdle(_device.get());
}

#pragma region Commands

GpuCommands& GpuDevice::GetCommands() {
    return *_commands;
}

VkCommandBuffer GpuDevice::GetCommandBuffer() {
    return _submissions.GetCommandBuffer();
}

uint64_t GpuDevice::Submit(const VkSemaphore signalWhenDone) {
    // What the recorder has open on a render target is recorded first: nothing can follow in this command buffer.
    _commands->EndRendering();
    return _submissions.Submit(signalWhenDone);
}

void GpuDevice::WaitForImage(const VkSemaphore imageAvailable) {
    _submissions.WaitForImage(imageAvailable);
}

void GpuDevice::FlushAndWait() {
    WaitFor(Submit());
    CollectGarbage();
}

void GpuDevice::WaitIdle() noexcept {
    try {
        FlushAndWait();
    } catch (const std::exception& exception) {
        // Nothing more can be done with the device: what is destroyed next is destroyed all the same.
        Log::Error("The GPU could not be waited for: {}", exception.what());
    }
    // The timeline counts the submissions, and presenting an image is not one. See "Second review" in Docs/Vulkan.md.
    vkDeviceWaitIdle(_device.get());
}

#pragma endregion

#pragma region Serials

uint64_t GpuDevice::GetCurrentSerial() const {
    return _submissions.GetCurrentSerial();
}

uint64_t GpuDevice::GetCompletedSerial() const {
    return _submissions.GetCompletedSerial();
}

bool GpuDevice::IsComplete(const uint64_t serial) const {
    return GetCompletedSerial() >= serial;
}

void GpuDevice::WaitFor(const uint64_t serial) {
    // What is still recorded is never done: it is sent first.
    if (serial == GetCurrentSerial()) {
        Submit();
    }
    _submissions.WaitFor(serial);
}

#pragma endregion

#pragma region Frames

void GpuDevice::BeginFrame() {
    // The frame that used this slot before: its commands are done, and what it used can be used again.
    WaitFor(_frameSerials[_frameIndex]);
    CollectGarbage();
}

uint64_t GpuDevice::EndFrame(const VkSemaphore signalWhenDone) {
    const uint64_t serial{Submit(signalWhenDone)};
    _frameSerials[_frameIndex] = serial;
    _frameIndex = (_frameIndex + 1) % VE::Gpu::FramesInFlight;
    return serial;
}

#pragma endregion

#pragma region Lifetime of objects

uint64_t GpuDevice::MakeId() {
    return ++_lastId;
}

void GpuDevice::Retire(std::move_only_function<void()> destroy) {
    _retired.Add(GetCurrentSerial(), std::move(destroy));
}

void GpuDevice::CollectGarbage() {
    const uint64_t completed{GetCompletedSerial()};
    _retired.Collect(completed);
    _submissions.Recycle(completed);
    _staging->Trim(completed);
}

#pragma endregion

#pragma region Getters

GpuSampler GpuDevice::GetSampler(const GpuSamplerDesc& description) {
    return _samplers.Get(description);
}

const GpuBindingLayout& GpuDevice::GetBindingLayout() const {
    return _bindingLayout;
}

VkInstance GpuDevice::GetInstance() const {
    return _instance.GetHandle();
}

VkPhysicalDevice GpuDevice::GetPhysicalDevice() const {
    return _gpu.Handle;
}

const VkPhysicalDeviceProperties& GpuDevice::GetProperties() const {
    return _gpu.Properties;
}

VkDevice GpuDevice::GetDevice() const {
    return _device.get();
}

VkQueue GpuDevice::GetQueue() const {
    return _submissions.GetQueue();
}

uint32_t GpuDevice::GetQueueFamily() const {
    return _gpu.QueueFamily;
}

VmaAllocator GpuDevice::GetAllocator() const {
    return _allocator.get();
}

#pragma endregion
