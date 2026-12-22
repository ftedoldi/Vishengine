// The rules of .claude/skills/cpp-modern-ecs/SKILL.md that can be checked by reading the source code.

#include "Support/SourceFiles.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <ranges>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using SourceFiles::ReadFolders;
using SourceFiles::SourceFile;

namespace {

std::vector<SourceFile> ReadEngineAndEditor() {
    return ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Editor", "Events", "Math", "Physics", "Platform", "RenderingComponents",
                        "Resources", "Shaders", "Systems"});
}

// The folders whose headers are documented with Doxygen. The others get there when they are rewritten.
const std::vector<std::string> DocumentedFolders{"Platform", "RenderingComponents", "Physics/Gpu"};

// What a brace that is still open belongs to.
struct Scope {
    // A namespace, a class, a struct or an enum: what is in it is declared, not run.
    bool IsDeclarative{};
    bool IsPrivate{};
};

std::string_view Trim(const std::string_view line) {
    const auto first{line.find_first_not_of(" \t\r")};
    return first == std::string_view::npos ? std::string_view{} : line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
}

std::vector<std::string_view> SplitLines(const std::string& text) {
    std::vector<std::string_view> lines{};
    for (const auto line : std::views::split(std::string_view{text}, '\n')) {
        lines.push_back(Trim(std::string_view{line}));
    }
    return lines;
}

bool IsPlainComment(const std::string_view line) {
    return line.starts_with("//") && !line.starts_with("///");
}

// Follows the braces from a line to the next, one that opens and one that closes at the most: the headers are laid out so.
void Advance(std::vector<Scope>& scopes, const std::string_view line) {
    static const std::regex declaration{R"(^(class|struct|enum|union|namespace)\b)"};
    if (line.starts_with("}") && !scopes.empty()) {
        scopes.pop_back();
    }
    if (line.ends_with("{")) {
        const bool isInPrivate{!scopes.empty() && scopes.back().IsPrivate};
        scopes.push_back({.IsDeclarative = std::regex_search(line.begin(), line.end(), declaration), .IsPrivate = isInPrivate});
    }
    if (!scopes.empty() && (line == "private:" || line == "public:")) {
        scopes.back().IsPrivate = line == "private:";
    }
}

// The numbers of the lines, from 1, with a plain comment where who uses the header looks.
std::vector<std::size_t> FindPlainCommentsInPublic(const SourceFile& header) {
    std::vector<std::size_t> found{};
    std::vector<Scope> scopes{};
    const auto lines{SplitLines(header.Text)};
    for (auto i{0uz}; i < lines.size(); ++i) {
        const bool isPublic{scopes.empty() || (scopes.back().IsDeclarative && !scopes.back().IsPrivate)};
        if (isPublic && IsPlainComment(lines[i])) {
            found.push_back(i + 1);
        }
        Advance(scopes, lines[i]);
    }
    return found;
}

}

TEST(CodeStyle, SourcesHaveNoTabsNorByteOrderMark) {
    const auto files{ReadEngineAndEditor()};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid("\t", "Indent with 4 spaces: see .clang-format.");
        EXPECT_FALSE(file.Text.starts_with("\xEF\xBB\xBF")) << file.Path.string() << ": saved with a byte order mark";
    }
}

TEST(CodeStyle, SmallValuesAreNotPassedByReference) {
    for (const auto& file : ReadEngineAndEditor()) {
        file.Forbid(R"(const (glm::vec[234]|glm::quat|ImVec[24])&\s*\w+\s*[,)])",
                    "Pass by value what is 16 bytes or less: a reference is an indirection, and may alias what the function writes.");
    }
}

TEST(CodeStyle, TypesSayTheirSizeAndConstIsNotCastAway) {
    for (const auto& file : ReadEngineAndEditor()) {
        file.Forbid(R"(\bunsigned int\b)", "Use uint32_t: the size is part of the type.");
        file.Forbid(R"(\bconst_cast\b)", "Write one function with an explicit object parameter (this Self& self) instead of two overloads.");
    }
}

TEST(CodeStyle, FilesIncludeWhatTheyNeedInsteadOfForwardDeclaring) {
    // Each would be a cycle of includes, but Traits, which every kind of collider specializes. A type nested in a class is its own business.
    const std::set<std::string> allowed{
        "KinematicColliders.h: Traits",
        "GpuDevice.h: GpuCommands",
        "GpuDevice.h: GpuStagingMemory",
        "GpuPipeline.h: GpuDevice",
        "VulkanMemory.h: GpuImageSpec",
        "LineDrawer.h: LineDrawer"};
    static const std::regex declaration{R"(\n(?:class|struct|union|enum class) (\w+)(?: : \w+)?;)"};
    std::set<std::string> found{};
    for (const auto& file : ReadEngineAndEditor()) {
        for (std::sregex_iterator match{file.Text.begin(), file.Text.end(), declaration}; match != std::sregex_iterator{}; ++match) {
            found.insert(file.Path.filename().string() + ": " + match->str(1));
        }
    }
    EXPECT_EQ(found, allowed) << "Include the header of the type. A forward declaration is for a cycle, and is listed here.";
}

TEST(CodeStyle, NoClassIsAFriendOfAnother) {
    for (const auto& file : ReadEngineAndEditor()) {
        file.Forbid(R"(\bfriend (class|struct)\b)",
                    "Give the thing to the class that owns it, or make what is asked a public function that is safe for anyone to call.");
    }
}

TEST(CodeStyle, ThePublicPartOfAHeaderIsDocumentedWithDoxygen) {
    auto files{ReadFolders(DocumentedFolders)};
    std::erase_if(files, [](const SourceFile& file) { return file.Path.extension() != ".h"; });
    ASSERT_FALSE(files.empty());
    for (const SourceFile& header : files) {
        for (const std::size_t line : FindPlainCommentsInPublic(header)) {
            ADD_FAILURE() << header.Path.string() << ":" << line << ": a comment for who uses the header is a /// @brief, @param, @pre, @note or @return.";
        }
        header.Forbid(R"(OpenGL|\bgl[A-Z]\w+)", "How it was done before is in Docs/Vulkan.md.");
    }
}

TEST(CodeStyle, ACommentIsOneOrTwoLines) {
    const auto files{ReadFolders(DocumentedFolders)};
    ASSERT_FALSE(files.empty());
    for (const SourceFile& file : files) {
        const auto lines{SplitLines(file.Text)};
        std::size_t length{0};
        for (auto i{0uz}; i < lines.size(); ++i) {
            // A tag of Doxygen starts another comment.
            const bool isContinued{length > 0 && lines[i].starts_with("//") && !lines[i].starts_with("/// @")};
            length = isContinued ? length + 1 : lines[i].starts_with("//") ? 1 : 0;
            EXPECT_NE(length, 3u) << file.Path.string() << ":" << i + 1 << ": the reasons go in Docs/, and the comment points there.";
        }
    }
}
