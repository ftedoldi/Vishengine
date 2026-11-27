#pragma once

#include <string>
#include <string_view>
#include <vector>

// Collects named timings (CPU scopes, GPU queries) so they can be inspected in the editor instead of being printed
// every frame. Entries keep the order in which they were first recorded.
class Profiler {
public:
    struct Entry {
        std::string Name{};

        // The most recent sample.
        float LastMilliseconds{};

        // Exponential moving average, which is far easier to read than per-frame values.
        float AverageMilliseconds{};
    };

    static void Record(std::string_view name, float milliseconds);

    [[nodiscard]] static const std::vector<Entry>& GetEntries();

private:
    static std::vector<Entry> _entries;
};
