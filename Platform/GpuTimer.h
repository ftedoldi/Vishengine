#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// Measures GPU time with GL_TIME_ELAPSED queries. CPU timers around GL calls only measure command submission,
// since the driver executes them asynchronously.
// Results are read a few frames later from a ring of queries, so reading never stalls the pipeline.
// Only one GpuTimer can be active (between Begin and End) at a time: GL_TIME_ELAPSED queries cannot be nested.
class GpuTimer {
public:
    GpuTimer();

    ~GpuTimer();

    GpuTimer(const GpuTimer&) = delete;

    GpuTimer& operator=(const GpuTimer&) = delete;

    GpuTimer(GpuTimer&&) = delete;

    GpuTimer& operator=(GpuTimer&&) = delete;

#pragma region Measurement

    void Begin();

    void End();

#pragma endregion

    // The most recent result the GPU has made available, in milliseconds.
    [[nodiscard]] std::optional<float> GetLatestMilliseconds() const;

private:
    void _collectAvailableResults();

    static constexpr std::size_t QueryCount{4};

    std::array<uint32_t, QueryCount> _queries{};

    // Number of queries issued so far; the next one uses _queries[_issuedCount % QueryCount].
    std::size_t _issuedCount{0};

    // Number of queries whose result has been read back.
    std::size_t _collectedCount{0};

    std::optional<float> _latestMilliseconds{};
};
