#pragma once

#include <filesystem>
#include <string>
#include <string_view>

/// @brief Where the files that the engine reads are, whatever the current working directory is.
namespace Paths {

#pragma region Directories

/// @brief The directory of the running executable.
[[nodiscard]] std::filesystem::path GetExecutableDirectory();

/// @brief The directory that has Assets/ in it: the one of the executable if the build copied them there, otherwise the source tree.
[[nodiscard]] const std::filesystem::path& GetResourceRoot();

/// @brief The sources of the shaders, only in the source tree: for what reads them as text. The engine runs the compiled ones.
[[nodiscard]] std::filesystem::path GetShadersDirectory();

/// @brief The compiled shaders: next to the executable, otherwise where the build made them.
[[nodiscard]] std::filesystem::path GetSpirvDirectory();

[[nodiscard]] std::filesystem::path GetAssetsDirectory();

/// @brief The fonts of the editor: next to the executable, otherwise in the sources of ImGui.
[[nodiscard]] std::filesystem::path GetFontsDirectory();

#pragma endregion

#pragma region Conversions

/// @brief The path in UTF-8, which ImGui, Assimp and the log read. On Windows path::string() is in another encoding, and may throw.
[[nodiscard]] std::string ToUtf8(const std::filesystem::path& path);

/// @param text In UTF-8.
[[nodiscard]] std::filesystem::path FromUtf8(std::string_view text);

#pragma endregion

}
