#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

/// @brief Measures how long the GPU takes for some commands. A result is there a few frames later, and nothing waits for it.
class GpuTimer {
public:
    explicit GpuTimer(GpuDevice& device);

    ~GpuTimer();

    GpuTimer(const GpuTimer&) = delete("owns a pool of queries");

    GpuTimer& operator=(const GpuTimer&) = delete("owns a pool of queries");

    GpuTimer(GpuTimer&&) = delete("owns a pool of queries");

    GpuTimer& operator=(GpuTimer&&) = delete("owns a pool of queries");

#pragma region Measurement

    /// @brief What is measured begins here: outside of the scope of a render target, which ends.
    void Begin();

    void End();

#pragma endregion

    /// @brief The most recent result. None until the GPU has made one, or ever on a GPU whose queue writes no timestamps.
    [[nodiscard]] std::optional<float> GetLatestMilliseconds() const;

private:
    void _collectAvailableResults();

    // Each measurement is two timestamps, one for each query.
    static constexpr std::size_t MeasurementCount{4};

    GpuDevice& _device;

    VE::Vulkan::Unique<VkQueryPool> _queryPool{};

    // The serial of the commands in which each measurement was written: its result is there when the GPU has done them.
    std::array<uint64_t, MeasurementCount> _serials{};

    // Number of measurements issued so far; the next one uses the place _issuedCount % MeasurementCount.
    std::size_t _issuedCount{0};

    // Number of measurements whose result has been read.
    std::size_t _collectedCount{0};

    // The bits of a timestamp that the queue writes: 0 when it writes none, and nothing is measured.
    uint64_t _timestampMask{~0ull};

    std::optional<float> _latestMilliseconds{};
};
