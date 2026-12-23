#pragma once

#include <filesystem>

/**
 * \brief What the program was started with.
 */
namespace CommandLine {

/**
 * \brief Finds the scene, or the model, that the program was asked to open: its first argument.
 * \param argc The number of arguments, as main gets it.
 * \param argv The arguments, as main gets them.
 * \return The path of the file, empty when no argument was given.
 */
[[nodiscard]] std::filesystem::path GetScenePath(int argc, const char* const* argv);

}
