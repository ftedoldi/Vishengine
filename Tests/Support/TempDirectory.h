#pragma once

#include <filesystem>
#include <string_view>

/**
 * \brief A new directory that is deleted, with everything in it, when the object goes.
 */
class TempDirectory {
public:
    TempDirectory();

    ~TempDirectory();

    TempDirectory(const TempDirectory&) = delete;

    TempDirectory& operator=(const TempDirectory&) = delete;

    /**
     * \brief Tells where the directory is.
     * \return The path of the directory.
     */
    [[nodiscard]] const std::filesystem::path& Path() const;

#pragma region Files

    /**
     * \brief Writes a file, and makes the directories that it needs.
     * \param relativePath The path of the file, relative to the directory.
     * \param content What the file holds.
     * \return The whole path of the file.
     */
    std::filesystem::path Write(const std::filesystem::path& relativePath, std::string_view content) const;  // NOLINT(modernize-use-nodiscard)

    /**
     * \brief Makes a directory inside this one.
     * \param relativePath The path of the new directory, relative to this one.
     * \return The whole path of the new directory.
     */
    [[nodiscard]] std::filesystem::path MakeDirectory(const std::filesystem::path& relativePath) const;

#pragma endregion

private:
    std::filesystem::path _path{};
};
