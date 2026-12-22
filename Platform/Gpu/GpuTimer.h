#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

/**
 * \brief Measures how long the GPU takes for some commands. A result is there a few frames later, and nothing waits
 *  for it.
 */
class GpuTimer {
public:
    /**
     * \brief Makes a timer without a result. On a GPU that cannot measure time it never has one, and the log says it.
     * \param device The GPU device. It outlives the timer.
     */
    explicit GpuTimer(GpuDevice& device);

    ~GpuTimer();

    GpuTimer(const GpuTimer&) = delete("owns a pool of queries");

    GpuTimer& operator=(const GpuTimer&) = delete("owns a pool of queries");

    GpuTimer(GpuTimer&&) = delete("owns a pool of queries");

    GpuTimer& operator=(GpuTimer&&) = delete("owns a pool of queries");

#pragma region Measurement

    /**
     * \brief Begins what is measured. It ends the drawing on the render target, and the next draw goes on with it.
     */
    void Begin();

    /**
     * \brief Ends what is measured, which must have been begun.
     */
    void End();

#pragma endregion

    /**
     * \brief Tells how long the commands took in the last measurement whose result is there.
     * \return The time, in milliseconds. None before the first result, which never comes on a GPU that cannot measure
     *  time.
     */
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
