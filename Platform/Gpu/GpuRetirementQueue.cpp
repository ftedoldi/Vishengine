#include "GpuRetirementQueue.h"

#include <algorithm>
#include <cassert>
#include <utility>

void GpuRetirementQueue::Add(const uint64_t serial, std::move_only_function<void()> destroy) {
    assert(_retired.empty() || _retired.back().Serial <= serial);
    _retired.push_back({.Serial = serial, .Destroy = std::move(destroy)});
}

void GpuRetirementQueue::Collect(const uint64_t completedSerial) {
    const auto firstPending{std::ranges::upper_bound(_retired, completedSerial, {}, &Retired::Serial)};
    std::ranges::for_each(_retired.begin(), firstPending, [](Retired& retired) { retired.Destroy(); });
    _retired.erase(_retired.begin(), firstPending);
}
