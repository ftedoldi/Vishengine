#pragma once

#include "Platform/Profiler.h"

#include <chrono>

// Measures the CPU time of a scope and records it in the Profiler (visible in the editor's Profiler panel).
class ScopedTimer {
public:
    explicit ScopedTimer(const char* name) : _name{name}, _start{std::chrono::steady_clock::now()} {}

    ~ScopedTimer() {
        const std::chrono::duration<float, std::milli> elapsed{std::chrono::steady_clock::now() - _start};
        Profiler::Record(_name, elapsed.count());
    }

    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;
    ScopedTimer(ScopedTimer&&) = delete;
    ScopedTimer& operator=(ScopedTimer&&) = delete;

private:
    const char* _name;
    std::chrono::steady_clock::time_point _start;
};

// Two levels of indirection so that __LINE__ is expanded before being pasted into the variable name.
#define PROFILE_SCOPE_CONCAT_INNER(a, b) a##b
#define PROFILE_SCOPE_CONCAT(a, b) PROFILE_SCOPE_CONCAT_INNER(a, b)
#define PROFILE_SCOPE(name) const ScopedTimer PROFILE_SCOPE_CONCAT(_scopedTimer, __LINE__){name}
