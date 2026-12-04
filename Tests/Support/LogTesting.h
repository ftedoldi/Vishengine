#pragma once

#include "Core/Log.h"

#include <string>
#include <string_view>
#include <vector>

namespace LogTesting {

#pragma region Queries

std::vector<LogEntry> Entries();

std::vector<std::string> Messages(LogLevel level);

bool HasMessage(LogLevel level, std::string_view text);

#pragma endregion

}
