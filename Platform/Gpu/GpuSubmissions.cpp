#include "GpuSubmissions.h"

#include "Platform/Gpu/VulkanBarriers.h"
#include "Platform/Gpu/VulkanCalls.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <iterator>
#include <limits>
#include <utility>

namespace {

using VE::Vulkan::Check;
using VE::Vulkan::Unique;

VkQueue FindQueue(const VkDevice device, const uint32_t queueFamily) {
    VkQueue queue{};
    vkGetDeviceQueue(device, queueFamily, 0, &queue);
    return queue;
}

// A timeline semaphore starts at 0 and only goes up.
Unique<VkSemaphore> MakeTimeline(const VkDevice device) {
    constexpr VkSemaphoreTypeCreateInfo typeInfo{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
        .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
        .initialValue = 0,
    };
    const VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &typeInfo};
    return VE::Vulkan::Create("vkCreateSemaphore", vkCreateSemaphore, device, info);
}

Unique<VkCommandPool> MakePool(const VkDevice device, const uint32_t queueFamily) {
    const VkCommandPoolCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = queueFamily,
    };
    return VE::Vulkan::Create("vkCreateCommandPool", vkCreateCommandPool, device, info);
}

}

GpuSubmissions::GpuSubmissions(const VkDevice device, const uint32_t queueFamily)
    : _device{device}, _queue{FindQueue(device, queueFamily)}, _timeline{MakeTimeline(device)}, _pool{MakePool(device, queueFamily)} {}

#pragma region Commands

VkCommandBuffer GpuSubmissions::GetCommandBuffer() {
    if (_open == VK_NULL_HANDLE) {
        _open = _takeFree();
        constexpr VkCommandBufferBeginInfo info{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        Check(vkBeginCommandBuffer(_open, &info), "vkBeginCommandBuffer");
    }
    return _open;
}

uint64_t GpuSubmissions::Submit(const VkSemaphore signalWhenDone) {
    const VkCommandBuffer commandBuffer{std::exchange(_open, VK_NULL_HANDLE)};
    if (commandBuffer != VK_NULL_HANDLE) {
        Check(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
    }
    const uint64_t serial{_nextSerial++};

    // The timeline counts this submission, and what presents an image waits for the other.
    const std::array<VkSemaphoreSubmitInfo, 2> signals{{
        {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = _timeline.get(), .value = serial, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT},
        {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = signalWhenDone, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT},
    }};
    const VkCommandBufferSubmitInfo commandBufferInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = commandBuffer};
    const VkSubmitInfo2 info{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = static_cast<uint32_t>(_imageWaits.size()),
        .pWaitSemaphoreInfos = _imageWaits.data(),
        .commandBufferInfoCount = commandBuffer != VK_NULL_HANDLE ? 1u : 0u,
        .pCommandBufferInfos = &commandBufferInfo,
        .signalSemaphoreInfoCount = signalWhenDone != VK_NULL_HANDLE ? 2u : 1u,
        .pSignalSemaphoreInfos = signals.data(),
    };
    Check(vkQueueSubmit2(_queue, 1, &info, VK_NULL_HANDLE), "vkQueueSubmit2");
    _imageWaits.clear();

    if (commandBuffer != VK_NULL_HANDLE) {
        _sent.push_back({commandBuffer, serial});
    }
    return serial;
}

void GpuSubmissions::WaitForImage(const VkSemaphore imageAvailable) {
    _imageWaits.push_back({.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = imageAvailable, .stageMask = VE::Vulkan::ImageFirstUseStages});
}

void GpuSubmissions::Recycle(const uint64_t completedSerial) {
    const auto firstRunning{std::ranges::upper_bound(_sent, completedSerial, {}, &Sent::Serial)};
    std::ranges::transform(_sent.begin(), firstRunning, std::back_inserter(_free), &Sent::CommandBuffer);
    _sent.erase(_sent.begin(), firstRunning);
}

#pragma endregion

#pragma region Serials

uint64_t GpuSubmissions::GetCurrentSerial() const {
    return _nextSerial;
}

uint64_t GpuSubmissions::GetCompletedSerial() const {
    uint64_t value{};
    Check(vkGetSemaphoreCounterValue(_device, _timeline.get(), &value), "vkGetSemaphoreCounterValue");
    return value;
}

void GpuSubmissions::WaitFor(const uint64_t serial) const {
    assert(serial < _nextSerial && "a serial that was not sent is never done");
    const VkSemaphore timeline{_timeline.get()};
    const VkSemaphoreWaitInfo info{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
        .semaphoreCount = 1,
        .pSemaphores = &timeline,
        .pValues = &serial,
    };
    Check(vkWaitSemaphores(_device, &info, std::numeric_limits<uint64_t>::max()), "vkWaitSemaphores");
}

#pragma endregion

VkQueue GpuSubmissions::GetQueue() const {
    return _queue;
}

VkCommandBuffer GpuSubmissions::_takeFree() {
    if (!_free.empty()) {
        const VkCommandBuffer commandBuffer{_free.back()};
        _free.pop_back();
        Check(vkResetCommandBuffer(commandBuffer, 0), "vkResetCommandBuffer");
        return commandBuffer;
    }
    const VkCommandBufferAllocateInfo info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = _pool.get(),
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    VkCommandBuffer commandBuffer{};
    Check(vkAllocateCommandBuffers(_device, &info, &commandBuffer), "vkAllocateCommandBuffers");
    return commandBuffer;
}
