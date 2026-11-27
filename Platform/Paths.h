#pragma once

#include <filesystem>

// Locates the runtime resources (Shaders/, Assets/) without relying on the current working directory.
namespace Paths {

// Directory containing the running executable.
[[nodiscard]] std::filesystem::path GetExecutableDirectory();

// The directory containing Shaders/ and Assets/: the executable's directory when the build copied them next to it
// (so the build output can be moved or shipped), otherwise the source tree the engine was built from.
[[nodiscard]] const std::filesystem::path& GetResourceRoot();

[[nodiscard]] std::filesystem::path GetShadersDirectory();

[[nodiscard]] std::filesystem::path GetAssetsDirectory();

// The editor fonts: copied next to the executable by the build, otherwise taken from the ImGui sources.
[[nodiscard]] std::filesystem::path GetFontsDirectory();

}
