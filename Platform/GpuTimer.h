#pragma once

#include <vulkan/vulkan_core.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

class GpuDevice;

// Measures GPU time with timestamps that the GPU writes in the commands. CPU timers around the calls only measure how long it takes to record
// them, since the GPU runs them later. Results are read a few frames later from a ring of queries, so reading never waits.
class GpuTimer {
public:
    explicit GpuTimer(GpuDevice& device);

    ~GpuTimer();

    GpuTimer(const GpuTimer&) = delete("owns a pool of queries");

    GpuTimer& operator=(const GpuTimer&) = delete("owns a pool of queries");

    GpuTimer(GpuTimer&&) = delete("owns a pool of queries");

    GpuTimer& operator=(GpuTimer&&) = delete("owns a pool of queries");

#pragma region Measurement

    void Begin();

    void End();

#pragma endregion

    // The most recent result the GPU has made available, in milliseconds. None yet, or ever on a GPU whose queue writes no timestamps.
    [[nodiscard]] std::optional<float> GetLatestMilliseconds() const;

private:
    void _collectAvailableResults();

    // Each measurement is two timestamps, one for each query.
    static constexpr std::size_t MeasurementCount{4};

    GpuDevice& _device;

    VkQueryPool _queryPool{};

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
