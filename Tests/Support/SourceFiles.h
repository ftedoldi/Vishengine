#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

// The sources of the project, for the tests that check the rules they must follow.
namespace SourceFiles {

struct SourceFile {
    std::filesystem::path Path{};
    std::string Text{};

    // Reported as a failure for each match.
    void Forbid(const std::string& pattern, const std::string& reason) const {
        const std::regex regex{pattern};
        for (std::sregex_iterator it{Text.begin(), Text.end(), regex}; it != std::sregex_iterator{}; ++it) {
            const auto line{1 + std::count(Text.begin(), Text.begin() + it->position(), '\n')};
            ADD_FAILURE() << Path.string() << ":" << line << ": " << it->str() << "\n" << reason;
        }
    }
};

inline std::vector<SourceFile> ReadFolder(const std::string& folder) {
    std::vector<SourceFile> files{};
    for (const auto& entry : std::filesystem::recursive_directory_iterator{std::filesystem::path{PROJECT_SOURCE_DIR} / folder}) {
        if (entry.path().extension() == ".h" || entry.path().extension() == ".cpp") {
            std::ifstream stream{entry.path()};
            std::stringstream text{};
            text << stream.rdbuf();
            files.push_back({entry.path(), text.str()});
        }
    }
    return files;
}

inline std::vector<SourceFile> ReadFolders(const std::vector<std::string>& folders) {
    std::vector<SourceFile> files{};
    for (const auto& folder : folders) {
        std::ranges::move(ReadFolder(folder), std::back_inserter(files));
    }
    return files;
}

inline std::vector<SourceFile> ReadSystems() { return ReadFolders({"Systems", "Editor/Systems"}); }

}
