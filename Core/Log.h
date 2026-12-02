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

// Engine-wide log. Messages are kept in memory for the editor console and echoed to stdout/stderr.
// Thread-safe: OpenGL debug messages may be reported from driver threads.
class Log {
public:
    static void Write(LogLevel level, std::string_view message);

    template<typename... Args>
    static void Info(std::format_string<Args...> format, Args&&... args) {
        Write(LogLevel::Info, std::format(format, std::forward<Args>(args)...));
    }

    template<typename... Args>
    static void Warning(std::format_string<Args...> format, Args&&... args) {
        Write(LogLevel::Warning, std::format(format, std::forward<Args>(args)...));
    }

    template<typename... Args>
    static void Error(std::format_string<Args...> format, Args&&... args) {
        Write(LogLevel::Error, std::format(format, std::forward<Args>(args)...));
    }

    static void Clear();

    // Locked, read-only access to the stored entries. Keep the view alive only for as long as needed.
    class EntriesView {
    public:
        [[nodiscard]] const std::deque<LogEntry>& Entries() const { return _entries; }

        // Incremented every time an entry is added or updated: lets the console detect new messages.
        [[nodiscard]] uint64_t Revision() const { return _revision; }

    private:
        friend class Log;

        // Members are initialized in declaration order, so the revision is read once the lock is held.
        EntriesView(std::mutex& mutex, const std::deque<LogEntry>& entries, const uint64_t& revision)
            : _lock{mutex}, _entries{entries}, _revision{revision} {}

        std::lock_guard<std::mutex> _lock;
        const std::deque<LogEntry>& _entries;
        uint64_t _revision{};
    };

    [[nodiscard]] static EntriesView GetEntries();

private:
    // Oldest entries are dropped beyond this limit.
    static constexpr std::size_t MaxEntries{5000};
};
