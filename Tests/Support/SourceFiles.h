#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

// The sources of the project, for the tests that check the rules they must follow.
namespace SourceFiles {

struct SourceFile {
    std::filesystem::path Path{};
    std::string Text{};

    // Reported as a failure for each match.
    void Forbid(const std::string& pattern, const std::string& reason) const;
};

#pragma region Reading

std::vector<SourceFile> ReadFolder(const std::string& folder);

std::vector<SourceFile> ReadFolders(const std::vector<std::string>& folders);

std::vector<SourceFile> ReadSystems();

#pragma endregion

}
