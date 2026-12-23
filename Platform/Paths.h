#pragma once

#include <filesystem>
#include <string>
#include <string_view>

/**
 * \brief Where the files that the engine reads are, whatever the current working directory is.
 */
namespace Paths {

#pragma region Directories

/**
 * \brief Finds the directory of the running program.
 * \return The directory of the executable, or the working directory when it cannot be found.
 */
[[nodiscard]] std::filesystem::path GetExecutableDirectory();

/**
 * \brief Finds the directory that has Assets/ in it: the source tree on the computer that built the program, so that
 *  what the editor saves is there and not in a build folder. Elsewhere the one of the executable, which has a copy.
 * \return The directory. It stays the same while the program runs.
 */
[[nodiscard]] const std::filesystem::path& GetResourceRoot();

/**
 * \brief Finds the sources of the shaders, for what reads them as text: the engine runs the compiled ones.
 * \return The directory of the sources, which is only in the source tree.
 */
[[nodiscard]] std::filesystem::path GetShadersDirectory();

/**
 * \brief Finds the compiled shaders, which are next to the executable or where the build made them.
 * \return The directory of the compiled shaders.
 */
[[nodiscard]] std::filesystem::path GetSpirvDirectory();

/**
 * \brief Finds the assets.
 * \return The directory of the assets.
 */
[[nodiscard]] std::filesystem::path GetAssetsDirectory();

/**
 * \brief Finds the fonts of the editor, which are next to the executable or in the source tree.
 * \return The directory of the fonts.
 */
[[nodiscard]] std::filesystem::path GetFontsDirectory();

#pragma endregion

#pragma region Conversions

/**
 * \brief Writes a path in UTF-8, the encoding that the libraries and the log read.
 * \param path The path to write.
 * \return The path in UTF-8. When its name is not valid Unicode, what is not ASCII in it is a question mark.
 */
[[nodiscard]] std::string ToUtf8(const std::filesystem::path& path);

/**
 * \brief Makes a path from a text.
 * \param text The path, in UTF-8.
 * \return The path.
 */
[[nodiscard]] std::filesystem::path FromUtf8(std::string_view text);

/**
 * \brief Names a file as a scene refers to it: from the directory of the assets when it is in there, so that the name
 *  holds on another computer too.
 * \param path The path of the file.
 * \return The name, in UTF-8 and with slashes. The whole path for a file that is somewhere else.
 */
[[nodiscard]] std::string NameAsset(const std::filesystem::path& path);

/**
 * \brief Finds the file that a scene refers to.
 * \param name What NameAsset() gave.
 * \return The path of the file.
 */
[[nodiscard]] std::filesystem::path FindAsset(std::string_view name);

#pragma endregion

}
