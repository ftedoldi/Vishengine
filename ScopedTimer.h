#pragma once

#include <chrono>

/**
 * \brief Measures the time that the CPU takes from here to the end of the scope, and records it in the Profiler.
 */
class ScopedTimer {
public:
    /**
     * \brief Begins to measure.
     * \param name The name of the timing. It outlives the timer.
     */
    explicit ScopedTimer(const char* name);

    ~ScopedTimer();

    ScopedTimer(const ScopedTimer&) = delete;

    ScopedTimer& operator=(const ScopedTimer&) = delete;

    ScopedTimer(ScopedTimer&&) = delete;

    ScopedTimer& operator=(ScopedTimer&&) = delete;

private:
    const char* _name;
    std::chrono::steady_clock::time_point _start;
};

/**
 * \brief Joins two names as they are written.
 * \param a The first name.
 * \param b The second name.
 */
#define PROFILE_SCOPE_CONCAT_INNER(a, b) a##b

/**
 * \brief Joins two names, each replaced by its value when it is a macro, e.g. __LINE__.
 * \param a The first name.
 * \param b The second name.
 */
#define PROFILE_SCOPE_CONCAT(a, b) PROFILE_SCOPE_CONCAT_INNER(a, b)

/**
 * \brief Measures the time that the CPU takes from here to the end of the scope. More than one can be in a scope, on
 *  different lines.
 * \param name The name of the timing, shown by the profiler of the editor.
 */
#define PROFILE_SCOPE(name) const ScopedTimer PROFILE_SCOPE_CONCAT(_scopedTimer, __LINE__){name}
