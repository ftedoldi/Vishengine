#include "SourceFiles.h"

#include <fstream>
#include <iterator>
#include <regex>
#include <sstream>

namespace SourceFiles {

void SourceFile::Forbid(const std::string& pattern, const std::string& reason) const {
    const std::regex regex{pattern};
    for (std::sregex_iterator it{Text.begin(), Text.end(), regex}; it != std::sregex_iterator{}; ++it) {
        const auto line{1 + std::count(Text.begin(), Text.begin() + it->position(), '\n')};
        ADD_FAILURE() << Path.string() << ":" << line << ": " << it->str() << "\n" << reason;
    }
}

#pragma region Reading

std::vector<SourceFile> ReadFolder(const std::string& folder) {
    std::vector<SourceFile> files{};
    for (const auto& entry : std::filesystem::recursive_directory_iterator{std::filesystem::path{PROJECT_SOURCE_DIR} / folder}) {
        if (entry.path().extension() == ".h" || entry.path().extension() == ".cpp") {
            const std::ifstream stream{entry.path()};
            std::stringstream text{};
            text << stream.rdbuf();
            files.push_back({entry.path(), text.str()});
        }
    }
    return files;
}

std::vector<SourceFile> ReadFolders(const std::vector<std::string>& folders) {
    std::vector<SourceFile> files{};
    for (const auto& folder : folders) {
        std::ranges::move(ReadFolder(folder), std::back_inserter(files));
    }
    return files;
}

std::vector<SourceFile> ReadSystems() {
    return ReadFolders({"Systems", "Editor/Systems", "Debug/Systems"});
}

#pragma endregion

}
