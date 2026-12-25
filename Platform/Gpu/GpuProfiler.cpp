#include "GpuProfiler.h"

#include "Platform/Profiler.h"

ScopedGpuTimer::ScopedGpuTimer(GpuTimer& timer, const std::string_view name) : _timer{timer}, _name{name} {
    _timer.Begin();
}

ScopedGpuTimer::~ScopedGpuTimer() {
    _timer.End();
    if (const auto milliseconds{_timer.GetLatestMilliseconds()}) {
        Profiler::Record(_name, *milliseconds);
    }
}

GpuProfiler::GpuProfiler(GpuDevice& device) : _device{device} {}

ScopedGpuTimer GpuProfiler::Measure(const std::string_view name) {
    auto found{_timers.find(name)};
    if (found == _timers.end()) {
        found = _timers.try_emplace(std::string{name}, _device).first;
    }
    // The name of the entry stays.
    return ScopedGpuTimer{found->second, found->first};
}
