#pragma once

#include <string>
#include <string_view>
#include <vector>

/**
 * \brief How long a part of the program takes.
 */
struct ProfilerEntry {
    std::string Name{};

    /**
     * \brief The last time that was recorded.
     */
    float LastMilliseconds{};

    /**
     * \brief An average that follows the last times, easier to read than each of them.
     */
    float AverageMilliseconds{};
};

/**
 * \brief Keeps by name how long the parts of the program take, on the CPU and on the GPU, for who shows it.
 */
class Profiler {
public:
    /**
     * \brief Records how long a part of the program took.
     * \param name The name of the part. The times with the same name go in one entry.
     * \param milliseconds The time, in milliseconds.
     */
    static void Record(std::string_view name, float milliseconds);

    /**
     * \brief Gives what was recorded.
     * \return One entry for each name, in the order in which the names were first recorded.
     */
    [[nodiscard]] static const std::vector<ProfilerEntry>& GetEntries();

private:
    static std::vector<ProfilerEntry> _entries;
};
