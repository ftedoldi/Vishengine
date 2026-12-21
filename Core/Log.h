#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

enum class LogLevel : uint8_t {
    Info,
    Warning,
    Error,
};

struct LogEntry {
    LogLevel Level{LogLevel::Info};

    std::string Message{};

    // Seconds since the logger was first used.
    double Timestamp{};

    // Consecutive identical messages are collapsed into a single entry (e.g. a GL error reported every frame).
    uint32_t RepeatCount{1};
};

// Locked, read-only access to the entries of the Log. Keep the view alive only for as long as needed.
class LogEntriesView {
public:
    // Locks the mutex until the view is destroyed. Log::GetEntries() makes it, with the mutex of the log.
    LogEntriesView(std::mutex& mutex, const std::deque<LogEntry>& entries, const uint64_t& revision);

#pragma region Getters

    [[nodiscard]] const std::deque<LogEntry>& Entries() const;

    // Incremented every time an entry is added or updated: lets the console detect new messages.
    [[nodiscard]] uint64_t Revision() const;

#pragma endregion

private:
    std::lock_guard<std::mutex> _lock;
    const std::deque<LogEntry>& _entries;
    uint64_t _revision{};
};

// Engine-wide log. Messages are kept in memory for the editor console and echoed to stdout/stderr.
// Thread-safe: the messages of the validation layer may be reported from driver threads.
class Log {
public:
#pragma region Writing

    static void Write(LogLevel level, std::string_view message);

    template<typename... Args>
    static void Info(std::format_string<Args...> format, Args&&... args);

    template<typename... Args>
    static void Warning(std::format_string<Args...> format, Args&&... args);

    template<typename... Args>
    static void Error(std::format_string<Args...> format, Args&&... args);

    static void Clear();

#pragma endregion

    [[nodiscard]] static LogEntriesView GetEntries();
};

#pragma region Writing

template<typename... Args>
void Log::Info(std::format_string<Args...> format, Args&&... args) {
    Write(LogLevel::Info, std::format(format, std::forward<Args>(args)...));
}

template<typename... Args>
void Log::Warning(std::format_string<Args...> format, Args&&... args) {
    Write(LogLevel::Warning, std::format(format, std::forward<Args>(args)...));
}

template<typename... Args>
void Log::Error(std::format_string<Args...> format, Args&&... args) {
    Write(LogLevel::Error, std::format(format, std::forward<Args>(args)...));
}

#pragma endregion
