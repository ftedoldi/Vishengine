#include "ScopedTimer.h"

#include "Platform/Profiler.h"

ScopedTimer::ScopedTimer(const char* const name) : _name{name}, _start{std::chrono::steady_clock::now()} {}

ScopedTimer::~ScopedTimer() {
    const std::chrono::duration<float, std::milli> elapsed{std::chrono::steady_clock::now() - _start};
    Profiler::Record(_name, elapsed.count());
}
