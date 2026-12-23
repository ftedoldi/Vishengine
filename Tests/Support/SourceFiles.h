#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

/**
 * \brief Reads the sources of the project, for the tests that check the rules they must follow.
 */
namespace SourceFiles {

/**
 * \brief A source file and its text.
 */
struct SourceFile {
    std::filesystem::path Path{};
    std::string Text{};

    /**
     * \brief Fails the test for each place of the file that matches a pattern.
     * \param pattern The regular expression that nothing may match.
     * \param reason What to do instead, for the message of the failure.
     */
    void Forbid(const std::string& pattern, const std::string& reason) const;
};

#pragma region Reading

/**
 * \brief Reads one file.
 * \param path The file, relative to the root of the project.
 * \return The file, with no text when it cannot be read.
 */
SourceFile ReadFile(const std::filesystem::path& path);

/**
 * \brief Reads the headers and the source files of a folder, and of the ones in it.
 * \param folder The folder, relative to the root of the project.
 * \return The files.
 */
std::vector<SourceFile> ReadFolder(const std::string& folder);

/**
 * \brief Reads the headers and the source files of several folders, and of the ones in them.
 * \param folders The folders, relative to the root of the project.
 * \return The files.
 */
std::vector<SourceFile> ReadFolders(const std::vector<std::string>& folders);

/**
 * \brief Reads the systems of the engine and of the editor.
 * \return The files.
 */
std::vector<SourceFile> ReadSystems();

#pragma endregion

}
