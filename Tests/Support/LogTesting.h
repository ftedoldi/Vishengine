#pragma once

#include "Core/Log.h"

#include <string>
#include <string_view>
#include <vector>

/**
 * \brief What the tests ask of the log.
 */
namespace LogTesting {

#pragma region Queries

/**
 * \brief Gives all that was logged.
 * \return The entries, the oldest first.
 */
std::vector<LogEntry> Entries();

/**
 * \brief Gives the messages of a level.
 * \param level The level to look for.
 * \return The messages, the oldest first.
 */
std::vector<std::string> Messages(LogLevel level);

/**
 * \brief Tells whether something was logged.
 * \param level The level of the message.
 * \param text A part of the message.
 * \return Whether a message of that level contains the text.
 */
bool HasMessage(LogLevel level, std::string_view text);

#pragma endregion

}
