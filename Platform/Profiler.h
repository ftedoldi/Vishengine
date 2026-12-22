#pragma once

#include <string>
#include <string_view>
#include <vector>

/// @brief A named timing of the Profiler.
struct ProfilerEntry {
    std::string Name{};

    /// @brief The last one recorded.
    float LastMilliseconds{};

    /// @brief An average that follows the last ones, easier to read than each of them.
    float AverageMilliseconds{};
};

/// @brief Keeps the timings of the program by name, of the CPU and of the GPU, for who shows them.
class Profiler {
public:
    static void Record(std::string_view name, float milliseconds);

    /// @brief In the order they were first recorded.
    [[nodiscard]] static const std::vector<ProfilerEntry>& GetEntries();

private:
    static std::vector<ProfilerEntry> _entries;
};
