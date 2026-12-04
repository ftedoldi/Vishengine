#include "LogTesting.h"

#include <algorithm>

namespace LogTesting {

#pragma region Queries

std::vector<LogEntry> Entries() {
    const auto log{Log::GetEntries()};
    return {log.Entries().begin(), log.Entries().end()};
}

std::vector<std::string> Messages(const LogLevel level) {
    std::vector<std::string> messages{};
    for (const auto& entry : Entries()) {
        if (entry.Level == level) {
            messages.push_back(entry.Message);
        }
    }
    return messages;
}

bool HasMessage(const LogLevel level, const std::string_view text) {
    return std::ranges::any_of(Messages(level), [text](const std::string& message) { return message.find(text) != std::string::npos; });
}

#pragma endregion

}
