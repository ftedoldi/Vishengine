#pragma once

#include <filesystem>

namespace CommandLine {

// The first command line argument, or an empty path.
[[nodiscard]] std::filesystem::path GetModelPath(int argc, const char* const* argv);

}
