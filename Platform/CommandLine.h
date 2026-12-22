#pragma once

#include <filesystem>

/// @brief What the program was started with.
namespace CommandLine {

/// @return The first argument, or an empty path.
[[nodiscard]] std::filesystem::path GetModelPath(int argc, const char* const* argv);

}
