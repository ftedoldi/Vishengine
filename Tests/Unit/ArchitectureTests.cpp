// The architectural rules that can be checked by reading the source code. The include of a forbidden header, or a call that hides a
// dependency between systems, fails here rather than being noticed much later.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace {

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

std::vector<SourceFile> ReadFolder(const std::string& folder) {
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

std::vector<SourceFile> ReadFolders(const std::vector<std::string>& folders) {
    std::vector<SourceFile> files{};
    for (const auto& folder : folders) {
        std::ranges::move(ReadFolder(folder), std::back_inserter(files));
    }
    return files;
}

std::vector<SourceFile> ReadSystems() { return ReadFolders({"Systems", "Editor/Systems"}); }

}

TEST(Architecture, SystemsDoNotKnowEachOther) {
    const auto files{ReadSystems()};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "(Editor/)?Systems/[^"]*")", "Systems communicate through components and resources.");
        // Without a folder, only the header of the same system.
        const std::regex localInclude{R"re(#include "(\w+System)\.h")re"};
        for (std::sregex_iterator it{file.Text.begin(), file.Text.end(), localInclude}; it != std::sregex_iterator{}; ++it) {
            EXPECT_EQ((*it)[1].str(), file.Path.stem().string()) << file.Path.string();
        }
    }
}

TEST(Architecture, SystemsDoNotKnowTheUserInterfaceNorThePipeline) {
    for (const auto& file : ReadSystems()) {
        file.Forbid(R"(#include "Editor/(?!Components/|Resources/|EditorSelection)[^"]*")", "The editor talks to the systems through components and resources.");
        file.Forbid(R"(#include "Core/(Engine|RenderPipeline|Game|Window|InputManager)\.h")", "Systems do not depend on what runs them.");
        file.Forbid(R"(#include "(imgui|ImGuizmo)[^"]*")", "The state of the user interface is a resource.");
    }
}

TEST(Architecture, TheEngineDoesNotKnowTheEditor) {
    const auto files{ReadFolders({"Camera", "Components", "Controllers", "Coordinates", "Core", "DataStructures", "Events", "Material", "Math", "Platform", "RenderingComponents",
                                  "Resources", "Shaders", "Systems"})};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "Editor/[^"]*")", "An application can do without the editor.");
        file.Forbid(R"(#include [<"](imgui|ImGuizmo)[^">]*[>"])", "Only the editor has a user interface.");
    }
}

TEST(Architecture, SystemsDoNotDispatchEvents) {
    for (const auto& file : ReadSystems()) {
        file.Forbid(R"(entt::dispatcher|\.trigger\s*[<(])", "A dispatched event is a hidden call: use components and resources.");
        file.Forbid(R"(std::function)", "A callback is a hidden call: use components and resources.");
    }
}

TEST(Architecture, SystemsHaveNoHiddenState) {
    for (const auto& file : ReadSystems()) {
        file.Forbid(R"(\n\s*(static|thread_local)\s+(?!constexpr|const)[^\n;()]*[;{=])", "The state belongs to components or resources.");
    }
}

TEST(Architecture, SystemsDeclareWhatTheyAccess) {
    for (const auto& file : ReadSystems()) {
        if (file.Path.extension() == ".h") {
            EXPECT_TRUE(std::regex_search(file.Text, std::regex{R"(//.*\bwrites:)"})) << file.Path.string();
        }
    }
}

TEST(Architecture, ComponentsAndResourcesAreOnlyData) {
    for (const auto* const folder : {"Components", "Resources", "Editor/Components", "Editor/Resources"}) {
        const auto files{ReadFolder(folder)};
        ASSERT_FALSE(files.empty());
        for (const auto& file : files) {
            file.Forbid(R"(#include "(Systems/|Editor/Systems/|Editor/\w+\.h)[^"]*")", "Data does not know who uses it.");
            file.Forbid(R"(\bvirtual\b|entt::registry\s*[*&]|std::function)", "Data has no behavior and does not refer to the registry.");
        }
    }
}

TEST(Architecture, TransformsAreOnlyChangedByTransformUtils) {
    for (const auto* const folder : {"Systems", "Editor", "Core", "Camera"}) {
        for (auto file : ReadFolder(folder)) {
            const auto name{file.Path.stem().string()};
            if (name == "TransformUtils" || name == "TransformSystem") {
                continue;
            }
            file.Forbid("#include \"Components/Transforms/TransformDirtyFlag.h\"", "Use TransformUtils, which sets the flag.");
            // Anything but checking whether it is there, or reading it as const. Comments do not count.
            file.Text = std::regex_replace(file.Text, std::regex{R"(//[^\n]*|(all_of|any_of)<[^>]*>)"}, "");
            file.Forbid("[<,]\\s*RelativeTransform\\s*[,>]", "Read it as const, change it with TransformUtils.");
        }
    }
}

TEST(Architecture, ThePanelsDoNotKnowTheSystems) {
    for (const auto& file : ReadFolder("Editor")) {
        const auto isPipeline{file.Path.stem() == "EditorApplication"};
        const auto isSystem{file.Path.parent_path().filename() == "Systems"};
        if (!isPipeline && !isSystem) {
            file.Forbid(R"(#include "(Editor/)?Systems/[^"]*")", "The editor talks to the systems through components and resources.");
        }
        file.Forbid(R"(\.trigger\s*[<(])", "The events are enqueued, and delivered at the sync point of the pipeline.");
    }
}
