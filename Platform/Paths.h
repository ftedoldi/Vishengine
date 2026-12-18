#pragma once

#include <filesystem>
#include <string>
#include <string_view>

// Locates the runtime resources (Spirv/, Assets/, Fonts/) without relying on the current working directory.
namespace Paths {

#pragma region Directories

// Directory containing the running executable.
[[nodiscard]] std::filesystem::path GetExecutableDirectory();

// The directory containing Assets/: the executable's directory when the build copied them next to it
// (so the build output can be moved or shipped), otherwise the source tree the engine was built from.
[[nodiscard]] const std::filesystem::path& GetResourceRoot();

// The sources of the shaders, which are only in the source tree: glslc compiles them when the engine is built, and the engine runs from the
// compiled ones. For the tests and the tools that read them as text.
[[nodiscard]] std::filesystem::path GetShadersDirectory();

// The compiled shaders: copied next to the executable by the build, otherwise where the build made them.
[[nodiscard]] std::filesystem::path GetSpirvDirectory();

[[nodiscard]] std::filesystem::path GetAssetsDirectory();

// The editor fonts: copied next to the executable by the build, otherwise taken from the ImGui sources.
[[nodiscard]] std::filesystem::path GetFontsDirectory();

#pragma endregion

#pragma region Conversions

// Conversions from and to UTF-8, the encoding used by ImGui, Assimp and the log. On Windows path::string() must not be used
// for them: it returns text in the ANSI code page, and throws when the path cannot be represented in it.
[[nodiscard]] std::string ToUtf8(const std::filesystem::path& path);

[[nodiscard]] std::filesystem::path FromUtf8(std::string_view text);

#pragma endregion

}
