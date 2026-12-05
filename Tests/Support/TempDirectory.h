#pragma once

#include <filesystem>
#include <string_view>

// A directory that is deleted, with everything in it, at the end of the test.
class TempDirectory {
public:
    TempDirectory();

    ~TempDirectory();

    TempDirectory(const TempDirectory&) = delete;

    TempDirectory& operator=(const TempDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& Path() const;

#pragma region Files

    // Returns its path. Often called for the file alone: not [[nodiscard]].
    std::filesystem::path Write(const std::filesystem::path& relativePath, std::string_view content) const;  // NOLINT(modernize-use-nodiscard)

    [[nodiscard]] std::filesystem::path MakeDirectory(const std::filesystem::path& relativePath) const;

#pragma endregion

private:
    std::filesystem::path _path{};
};
