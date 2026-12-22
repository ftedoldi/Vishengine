#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

/**
 * \brief How serious a message of the log is.
 */
enum class LogLevel : uint8_t {
    Info,
    Warning,
    Error,
};

/**
 * \brief A message of the log.
 */
struct LogEntry {
    LogLevel Level{LogLevel::Info};

    std::string Message{};

    /**
     * \brief When it was written the first time, in seconds since the log was first used.
     */
    double Timestamp{};

    /**
     * \brief How many times it was written in a row: the messages that are the same become one.
     */
    uint32_t RepeatCount{1};
};

/**
 * \brief The messages of the log, which stay as they are while it exists. Keep it for a short time: meanwhile who
 *  writes to the log waits, and the thread that has it must not write.
 */
class LogEntriesView {
public:
    /**
     * \brief Waits until nobody writes to the log. Log::GetEntries() makes it.
     * \param mutex What protects the log. It is locked until the view is destroyed.
     * \param entries The messages. They outlive the view.
     * \param revision The number of the last change of the log.
     */
    LogEntriesView(std::mutex& mutex, const std::deque<LogEntry>& entries, const uint64_t& revision);

#pragma region Getters

    /**
     * \brief Gives the messages, the oldest first.
     * \return The messages, valid as long as the view.
     */
    [[nodiscard]] const std::deque<LogEntry>& Entries() const;

    /**
     * \brief Tells whether the log has changed, when compared with the number of another view.
     * \return A number that grows whenever a message is added, repeated or removed by Clear().
     */
    [[nodiscard]] uint64_t Revision() const;

#pragma endregion

private:
    std::lock_guard<std::mutex> _lock;
    const std::deque<LogEntry>& _entries;
    uint64_t _revision{};
};

/**
 * \brief The log of the engine. The messages are kept for the console of the editor and also written to the terminal.
 *  Every thread can use it.
 */
class Log {
public:
#pragma region Writing

    /**
     * \brief Writes a message.
     * \param level How serious the message is.
     * \param message The message.
     */
    static void Write(LogLevel level, std::string_view message);

    /**
     * \brief Writes a message about something that went as it should.
     * \tparam Args The types of the values in the message.
     * \param format The message, written as for std::format.
     * \param args The values in the message.
     */
    template<typename... Args>
    static void Info(std::format_string<Args...> format, Args&&... args);

    /**
     * \brief Writes a message about something that is not as it should be, but does not stop the work.
     * \tparam Args The types of the values in the message.
     * \param format The message, written as for std::format.
     * \param args The values in the message.
     */
    template<typename... Args>
    static void Warning(std::format_string<Args...> format, Args&&... args);

    /**
     * \brief Writes a message about something that could not be done.
     * \tparam Args The types of the values in the message.
     * \param format The message, written as for std::format.
     * \param args The values in the message.
     */
    template<typename... Args>
    static void Error(std::format_string<Args...> format, Args&&... args);

    /**
     * \brief Removes every message. What is in the terminal stays.
     */
    static void Clear();

#pragma endregion

    /**
     * \brief Gives the messages that are kept, the last few thousands.
     * \return The messages. While it exists, who writes to the log waits.
     */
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
