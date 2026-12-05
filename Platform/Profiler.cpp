#include "Profiler.h"

#include <algorithm>

std::vector<ProfilerEntry> Profiler::_entries{};

void Profiler::Record(const std::string_view name, const float milliseconds) {
    // A linear search is fine: there are only a handful of entries.
    const auto it{std::ranges::find_if(_entries, [name](const ProfilerEntry& entry) { return entry.Name == name; })};
    if (it == _entries.end()) {
        _entries.push_back(ProfilerEntry{std::string{name}, milliseconds, milliseconds});
        return;
    }

    constexpr float smoothing{0.05f};
    it->LastMilliseconds = milliseconds;
    it->AverageMilliseconds += (milliseconds - it->AverageMilliseconds) * smoothing;
}

const std::vector<ProfilerEntry>& Profiler::GetEntries() {
    return _entries;
}
