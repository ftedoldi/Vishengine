#include "Log.h"

#include <chrono>
#include <cstdio>
#include <utility>

namespace {

// Oldest entries are dropped beyond this limit.
constexpr std::size_t MaxEntries{5000};

struct LogStorage {
    // The messages of the validation layer may come from threads of the driver.
    std::mutex Mutex{};
    std::deque<LogEntry> Entries{};
    uint64_t Revision{};
    std::chrono::steady_clock::time_point StartTime{std::chrono::steady_clock::now()};
};

// Function-local static: safe to use from static initializers of other translation units.
LogStorage& GetStorage() {
    static LogStorage storage{};
    return storage;
}

const char* LevelPrefix(const LogLevel level) {
    switch (level) {
        case LogLevel::Info:    return "[info]";
        case LogLevel::Warning: return "[warning]";
        case LogLevel::Error:   return "[error]";
    }
    std::unreachable();
}

}

#pragma region Writing

void Log::Write(const LogLevel level, const std::string_view message) {
    auto& storage{GetStorage()};

    // Echo to the terminal as well, which is useful when the editor UI is not available (e.g. startup failures).
    std::FILE* const stream{level == LogLevel::Info ? stdout : stderr};
    std::fprintf(stream, "%s %.*s\n", LevelPrefix(level), static_cast<int>(message.size()), message.data());
    if (level != LogLevel::Info) {
        // Make sure problems reach the terminal (or a redirected file) even if the process is killed right after.
        std::fflush(stream);
    }

    const std::lock_guard lock{storage.Mutex};
    ++storage.Revision;

    if (!storage.Entries.empty()) {
        auto& last{storage.Entries.back()};
        if (last.Level == level && last.Message == message) {
            ++last.RepeatCount;
            return;
        }
    }

    const std::chrono::duration<double> elapsed{std::chrono::steady_clock::now() - storage.StartTime};
    storage.Entries.push_back(LogEntry{level, std::string{message}, elapsed.count(), 1});
    if (storage.Entries.size() > MaxEntries) {
        storage.Entries.pop_front();
    }
}

void Log::Clear() {
    auto& storage{GetStorage()};
    const std::lock_guard lock{storage.Mutex};
    storage.Entries.clear();
    ++storage.Revision;
}

#pragma endregion

// Members are initialized in declaration order, so the revision is read once the lock is held.
LogEntriesView::LogEntriesView(std::mutex& mutex, const std::deque<LogEntry>& entries, const uint64_t& revision)
    : _lock{mutex}, _entries{entries}, _revision{revision} {}

#pragma region LogEntriesView getters

const std::deque<LogEntry>& LogEntriesView::Entries() const {
    return _entries;
}

uint64_t LogEntriesView::Revision() const {
    return _revision;
}

#pragma endregion

LogEntriesView Log::GetEntries() {
    auto& storage{GetStorage()};
    return LogEntriesView{storage.Mutex, storage.Entries, storage.Revision};
}
