#pragma once

#include <string>
#include <string_view>
#include <vector>

// A named timing of the Profiler.
struct ProfilerEntry {
    std::string Name{};

    // The most recent sample.
    float LastMilliseconds{};

    // Exponential moving average, which is far easier to read than per-frame values.
    float AverageMilliseconds{};
};

// Collects named timings (CPU scopes, GPU queries) so they can be inspected in the editor instead of being printed
// every frame. Entries keep the order in which they were first recorded.
class Profiler {
public:
    static void Record(std::string_view name, float milliseconds);

    [[nodiscard]] static const std::vector<ProfilerEntry>& GetEntries();

private:
    static std::vector<ProfilerEntry> _entries;
};
