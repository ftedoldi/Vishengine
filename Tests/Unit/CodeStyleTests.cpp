// The rules of .claude/skills/cpp-modern-ecs/SKILL.md that can be checked by reading the source code.

#include "Support/SourceFiles.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <concepts>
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
    return ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Debug", "Editor", "Events", "Math", "Physics", "Platform", "RenderingComponents",
                        "Resources", "Shaders", "Systems", "Threading"});
}

std::vector<SourceFile> ReadHeaders() {
    auto files{ReadEngineAndEditor()};
    std::erase_if(files, [](const SourceFile& file) { return file.Path.extension() != ".h"; });
    return files;
}

// The folders whose plain comments are one or two lines too. The others get there when they are rewritten.
const std::vector<std::string> ShortCommentFolders{"Platform", "RenderingComponents", "Physics/Gpu"};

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

// Not the contract of a system, which goes on after more spaces, nor what is said to a tool, nor code that is commented out.
bool IsPlainComment(const std::string_view line) {
    static const std::regex plain{R"(^///?/? (?! |reads:|writes:|NOLINT))"};
    return std::regex_search(line.begin(), line.end(), plain);
}

// Only what is surely a function that Doxygen has no text for: not an override, not a definition below its class.
bool IsUndocumentedFunction(const std::vector<std::string_view>& lines, std::size_t i) {
    static const std::regex function{R"(^(\[\[nodiscard\]\]|void|explicit|static) [^={]*\()"};
    static const std::regex exempt{R"(\boverride\b|= *(delete|default)|\w>?::~?\w+\()"};
    const auto line{lines[i]};
    if (!std::regex_search(line.begin(), line.end(), function) || std::regex_search(line.begin(), line.end(), exempt)) {
        return false;
    }
    // Up over its template and its requires clause.
    while (i > 0 && !lines[i - 1].empty() && !std::string_view{";{}:/"}.contains(lines[i - 1].back())) {
        --i;
    }
    return i == 0 || lines[i - 1] != "*/";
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

// The numbers of the lines, from 1, that isWrong accepts where who uses the header looks. It takes all the lines, and the index of one.
template<std::predicate<const std::vector<std::string_view>&, std::size_t> Predicate>
std::vector<std::size_t> FindInPublic(const SourceFile& header, const Predicate isWrong) {
    std::vector<std::size_t> found{};
    std::vector<Scope> scopes{};
    const auto lines{SplitLines(header.Text)};
    for (auto i{0uz}; i < lines.size(); ++i) {
        const bool isPublic{scopes.empty() || (scopes.back().IsDeclarative && !scopes.back().IsPrivate)};
        if (isPublic && isWrong(lines, i)) {
            found.push_back(i + 1);
        }
        Advance(scopes, lines[i]);
    }
    return found;
}

// The names that a pattern finds in the files, each as "File.h: Name". The name is the first group of the pattern.
std::set<std::string> FindNames(const std::vector<SourceFile>& files, const std::regex& pattern) {
    std::set<std::string> found{};
    for (const auto& file : files) {
        for (std::sregex_iterator match{file.Text.begin(), file.Text.end(), pattern}; match != std::sregex_iterator{}; ++match) {
            found.insert(file.Path.filename().string() + ": " + match->str(1));
        }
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
    EXPECT_EQ(FindNames(ReadEngineAndEditor(), declaration), allowed) << "Include the header of the type. A forward declaration is for a cycle, and is listed here.";
}

TEST(CodeStyle, WhatOnlyTheSourceFileUsesIsNotInTheHeader) {
    // It writes the private members of the texture that it makes.
    const std::set<std::string> allowed{"Texture.h: _fromTexels"};
    static const std::regex function{R"(\bstatic [^;=(\n]*\b(_\w+)\()"};
    EXPECT_EQ(FindNames(ReadHeaders(), function), allowed) << "A private static function does not touch the object: put it in the unnamed namespace of the source file.";
}

TEST(CodeStyle, NoClassIsAFriendOfAnother) {
    for (const auto& file : ReadEngineAndEditor()) {
        file.Forbid(R"(\bfriend (class|struct)\b)",
                    "Give the thing to the class that owns it, or make what is asked a public function that is safe for anyone to call.");
    }
}

TEST(CodeStyle, ThePublicPartOfAHeaderIsDocumentedWithDoxygen) {
    const auto headers{ReadHeaders()};
    ASSERT_FALSE(headers.empty());
    for (const SourceFile& header : headers) {
        for (const std::size_t line : FindInPublic(header, [](const auto& lines, const std::size_t i) { return IsPlainComment(lines[i]); })) {
            ADD_FAILURE() << header.Path.string() << ":" << line << ": a comment for who uses the header is a block with \\brief, \\tparam, \\param and \\return.";
        }
        for (const std::size_t line : FindInPublic(header, IsUndocumentedFunction)) {
            ADD_FAILURE() << header.Path.string() << ":" << line << ": say what it does, what it takes and what it returns.";
        }
        header.Forbid(R"(OpenGL|\bgl(?!TF)[A-Z]\w+)", "How it was done before is in Docs/Vulkan.md.");
    }
}

TEST(CodeStyle, DoxygenIsWrittenInOneStyle) {
    static const std::regex tag{R"(^\* \\(brief|tparam|param|return) \S)"};
    for (const SourceFile& header : ReadHeaders()) {
        header.Forbid(R"(@(brief|tparam|param|return)\b)", "A tag begins with a backslash.");
        header.Forbid(R"(/\*\*[^\n]*\S)", "A block opens on a line of its own.");
        const auto lines{SplitLines(header.Text)};
        std::size_t length{0};
        for (auto i{0uz}; i < lines.size(); ++i) {
            const auto line{lines[i]};
            if (!line.starts_with("* ")) {
                length = 0;
                continue;
            }
            const bool isTag{std::regex_search(line.begin(), line.end(), tag)};
            EXPECT_TRUE(isTag || (length > 0 && line.starts_with("*  "))) << header.Path.string() << ":" << i + 1 << ": a line begins with a tag, or goes on with it.";
            length = isTag ? 1 : length + 1;
            EXPECT_NE(length, 3u) << header.Path.string() << ":" << i + 1 << ": a tag is one or two lines.";
        }
    }
}

TEST(CodeStyle, ACommentIsOneOrTwoLines) {
    const auto files{ReadFolders(ShortCommentFolders)};
    ASSERT_FALSE(files.empty());
    for (const SourceFile& file : files) {
        const auto lines{SplitLines(file.Text)};
        std::size_t length{0};
        for (auto i{0uz}; i < lines.size(); ++i) {
            length = lines[i].starts_with("//") ? length + 1 : 0;
            EXPECT_NE(length, 3u) << file.Path.string() << ":" << i + 1 << ": the reasons go in Docs/, and the comment points there.";
        }
    }
}
