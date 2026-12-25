#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuTimer.h"

#include <functional>
#include <map>
#include <string>
#include <string_view>

/**
 * \brief Measures the time that the GPU takes for the commands from here to the end of the scope, and records it in the
 *  Profiler: the time of a few frames ago, because nothing waits for it.
 */
class ScopedGpuTimer {
public:
    /**
     * \brief Begins to measure.
     * \param timer What measures. It outlives this object, and measures nothing else until then.
     * \param name The name of the timing. It outlives this object.
     */
    ScopedGpuTimer(GpuTimer& timer, std::string_view name);

    ~ScopedGpuTimer();

    ScopedGpuTimer(const ScopedGpuTimer&) = delete("it ends the measure once");

    ScopedGpuTimer& operator=(const ScopedGpuTimer&) = delete("it ends the measure once");

    ScopedGpuTimer(ScopedGpuTimer&&) = delete("it ends the measure once");

    ScopedGpuTimer& operator=(ScopedGpuTimer&&) = delete("it ends the measure once");

private:
    GpuTimer& _timer;

    std::string_view _name;
};

/**
 * \brief Measures how long the GPU takes for the parts of a frame, each by its name.
 */
class GpuProfiler {
public:
    /**
     * \brief Makes a profiler that has measured nothing.
     * \param device The GPU device. It outlives the profiler.
     */
    explicit GpuProfiler(GpuDevice& device);

    /**
     * \brief Measures the commands from here to the end of the scope that keeps the result. The measures can be one inside
     *  another.
     * \param name The name of the timing, shown by the profiler of the editor. Each is used once in a frame.
     * \return What ends the measure when it goes.
     */
    [[nodiscard]] ScopedGpuTimer Measure(std::string_view name);

private:
    GpuDevice& _device;

    std::map<std::string, GpuTimer, std::less<>> _timers{};
};
