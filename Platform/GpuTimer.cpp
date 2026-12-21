#include "GpuTimer.h"

#include "Core/Log.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Platform/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <vector>

namespace {

using VE::Vulkan::Check;

uint64_t TimestampMask(const VkPhysicalDevice physicalDevice, const uint32_t queueFamily) {
    uint32_t count{};
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &count, families.data());
    const uint32_t bits{families[queueFamily].timestampValidBits};
    return bits >= 64 ? ~0ull : (1ull << bits) - 1;
}

}

GpuTimer::GpuTimer(GpuDevice& device) : _device{device}, _timestampMask{TimestampMask(device.GetPhysicalDevice(), device.GetQueueFamily())} {
    constexpr VkQueryPoolCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_TIMESTAMP,
        .queryCount = static_cast<uint32_t>(MeasurementCount * 2),
    };
    Check(vkCreateQueryPool(_device.GetDevice(), &info, nullptr, &_queryPool), "vkCreateQueryPool");
    if (_timestampMask == 0) {
        Log::Warning("The queue of the GPU writes no timestamps: GPU times are not measured");
    }
}

GpuTimer::~GpuTimer() {
    // The commands that write in it may not be done.
    _device.Retire([device = _device.GetDevice(), pool = _queryPool] { vkDestroyQueryPool(device, pool, nullptr); });
}

#pragma region Measurement

void GpuTimer::Begin() {
    if (_timestampMask == 0) {
        return;
    }
    _collectAvailableResults();

    // Every measurement is still in flight: drop the oldest result rather than waiting for it.
    if (_issuedCount - _collectedCount == MeasurementCount) {
        ++_collectedCount;
    }

    const auto first{static_cast<uint32_t>(_issuedCount % MeasurementCount * 2)};
    auto& commands{_device.GetCommands()};
    // A query is reset outside of the scope of a render target.
    commands._endRendering();
    const VkCommandBuffer commandBuffer{commands._getCommandBuffer()};
    vkCmdResetQueryPool(commandBuffer, _queryPool, first, 2);
    vkCmdWriteTimestamp2(commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, _queryPool, first);
}

void GpuTimer::End() {
    if (_timestampMask == 0) {
        return;
    }
    const auto first{static_cast<uint32_t>(_issuedCount % MeasurementCount * 2)};
    vkCmdWriteTimestamp2(_device.GetCommands()._getCommandBuffer(), VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, _queryPool, first + 1);
    _serials[_issuedCount % MeasurementCount] = _device.GetCurrentSerial();
    ++_issuedCount;
}

#pragma endregion

std::optional<float> GpuTimer::GetLatestMilliseconds() const {
    return _latestMilliseconds;
}

void GpuTimer::_collectAvailableResults() {
    // They complete in order, so stop at the first one that is not ready yet.
    while (_collectedCount < _issuedCount) {
        const auto place{_collectedCount % MeasurementCount};
        if (!_device.IsComplete(_serials[place])) {
            return;
        }
        std::array<uint64_t, 2> timestamps{};
        Check(vkGetQueryPoolResults(_device.GetDevice(), _queryPool, static_cast<uint32_t>(place * 2), 2, sizeof(timestamps), timestamps.data(), sizeof(uint64_t),
                                    VK_QUERY_RESULT_64_BIT),
              "vkGetQueryPoolResults");
        const uint64_t ticks{((timestamps[1] & _timestampMask) - (timestamps[0] & _timestampMask)) & _timestampMask};
        const double nanoseconds{static_cast<double>(ticks) * static_cast<double>(_device.GetProperties().limits.timestampPeriod)};
        _latestMilliseconds = static_cast<float>(nanoseconds / 1'000'000.0);
        ++_collectedCount;
    }
}
