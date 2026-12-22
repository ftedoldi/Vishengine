// The architectural rules that can be checked by reading the source code. The include of a forbidden header, or a call that hides a
// dependency between systems, fails here rather than being noticed much later.

#include "Support/SourceFiles.h"

#include <gtest/gtest.h>

#include <ankerl/unordered_dense.h>

#include <algorithm>
#include <regex>
#include <string>
#include <vector>

using SourceFiles::ReadFolder;
using SourceFiles::ReadFolders;
using SourceFiles::ReadSystems;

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
    const auto files{ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Events", "Math", "Physics", "Platform", "RenderingComponents",
                                  "Resources", "Shaders", "Systems"})};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "Editor/[^"]*")", "An application can do without the editor.");
        file.Forbid(R"(#include [<"](imgui|ImGuizmo)[^">]*[>"])", "Only the editor has a user interface.");
    }
}

TEST(Architecture, OnlyThePlatformSpeaksVulkan) {
    const std::string vulkanName{R"(\b(Vk[A-Z]\w*|VK_[A-Z0-9_]+|vk[A-Z]\w*)\b|#include [<"]vulkan/)"};
    const auto engine{ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Events", "Math", "Physics", "RenderingComponents",
                                   "Resources", "Shaders", "Systems"})};
    ASSERT_FALSE(engine.empty());
    for (const auto& file : engine) {
        file.Forbid(vulkanName, "Above Platform/Gpu/ the GPU is asked with the types of the engine.");
    }
    for (const auto& file : ReadFolder("Platform")) {
        if (file.Path.parent_path().filename() != "Gpu") {
            file.Forbid(vulkanName, "What speaks Vulkan is in Platform/Gpu/.");
        }
    }
    // The backend of ImGui draws with Vulkan commands of its own: the files that give it what it needs are the border.
    const std::regex backend{R"(^(ImGuiVulkanBackend|ImageTextures|GUIDrawer)$)"};
    for (const auto& file : ReadFolder("Editor")) {
        if (!std::regex_match(file.Path.stem().string(), backend)) {
            file.Forbid(vulkanName, "In the editor only the backend of ImGui speaks Vulkan.");
        }
    }
}

TEST(Architecture, WhatIsKeptOfTheGpuDoesNotIncludeVulkan) {
    // The headers that the headers of the engine include. The device and the recorder are not among them: a reference to them is enough.
    std::vector<std::string> toRead{"GpuBuffer.h", "GpuFormat.h", "GpuHostBuffer.h", "GpuImage.h", "GpuPipeline.h", "GpuReadRequest.h", "GpuSampler.h", "GpuTimer.h", "Framebuffer.h"};
    const auto files{ReadFolder("Platform")};
    const std::regex platformInclude{R"re(#include "Platform/(?:\w+/)?(\w+\.h)")re"};
    ankerl::unordered_dense::set<std::string> read{};
    while (!toRead.empty()) {
        const std::string name{toRead.back()};
        toRead.pop_back();
        const auto file{std::ranges::find_if(files, [&name](const auto& candidate) { return candidate.Path.filename().string() == name; })};
        ASSERT_NE(file, files.end()) << name;
        if (!read.insert(name).second) {
            continue;
        }
        file->Forbid(R"(#include [<"]vulkan/)", "VulkanForward.h declares the handles: who draws with the engine does not compile the headers of Vulkan.");
        for (std::sregex_iterator it{file->Text.begin(), file->Text.end(), platformInclude}; it != std::sregex_iterator{}; ++it) {
            toRead.push_back((*it)[1].str());
        }
    }
}

TEST(Architecture, ThePlatformDoesNotKnowTheEngine) {
    const auto files{ReadFolder("Platform")};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "(?!Platform/|Shaders/|Core/Log\.h")[^"/]+/[^"]*")", "It is what the rest stands on: only the log, and what the shaders and C++ share.");
    }
}

TEST(Architecture, SystemsDoNotDispatchEvents) {
    for (const auto& file : ReadSystems()) {
        file.Forbid(R"(entt::dispatcher|\.trigger\s*[<(])", "A dispatched event is a hidden call: use components and resources.");
        file.Forbid(R"(std::(move_only_)?function)", "A callback is a hidden call: use components and resources.");
    }
}

TEST(Architecture, SystemsHaveNoHiddenState) {
    for (const auto& file : ReadSystems()) {
        file.Forbid(R"(\n\s*(static|thread_local)\s+(?!constexpr|const)[^\n;()]*[;{=])", "The state belongs to components or resources.");
    }
}

TEST(Architecture, ComponentsAndResourcesAreOnlyData) {
    for (const auto* const folder : {"Components", "Resources", "Editor/Components", "Editor/Resources"}) {
        const auto files{ReadFolder(folder)};
        ASSERT_FALSE(files.empty());
        for (const auto& file : files) {
            file.Forbid(R"(#include "(Systems/|Editor/Systems/|Editor/\w+\.h)[^"]*")", "Data does not know who uses it.");
            file.Forbid(R"(\bvirtual\b|entt::registry\s*[*&]|std::(move_only_)?function)", "Data has no behavior and does not refer to the registry.");
            file.Forbid(R"(shared_ptr|unique_ptr|#include "AssetStores/(?!Handle))", "Data refers to the assets with handles.");
        }
    }
}

TEST(Architecture, TheAssetsDoNotKnowWhoUsesThem) {
    const auto files{ReadFolder("AssetStores")};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "(Systems|RenderingComponents|Editor)/[^"]*")", "The stores only keep the assets.");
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

TEST(Architecture, TheSolverDoesNotKnowTheScene) {
    const auto files{ReadFolder("Physics")};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include [<"](entt/|Components/|Resources/|Systems/|Core/))", "The particles are not entities: the solver only knows its arrays.");
    }
}

TEST(Architecture, OnlyThePhysicsMakesTheBodies) {
    const auto files{ReadFolders({"AssetStores", "Camera", "Core", "Editor", "RenderingComponents", "Systems"})};
    for (const auto& file : files) {
        if (file.Path.stem() != "PhysicsSystem") {
            file.Forbid(R"(emplace\w*<\s*ParticleBody\s*>)", "Add a Rope (with PhysicsFactory): PhysicsSystem makes its particles, and their ParticleBody.");
        }
    }
}

TEST(Architecture, VisibleObjectsAreOnlyMadeByTheirFactory) {
    const auto files{ReadFolders({"AssetStores", "Camera", "Core", "Editor", "RenderingComponents", "Systems"})};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        if (file.Path.stem() != "MeshNodeFactory") {
            file.Forbid(R"(emplace\w*<\s*(MeshNode|MeshOwner)\s*>)", "Use MeshNodeFactory, which knows all the components they need.");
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

// ---------------------------------------------------------------------------------------------------------------------
// The rules of the cpp-modern-ecs skill that can be checked by reading the sources.
// ---------------------------------------------------------------------------------------------------------------------

namespace {

std::vector<SourceFiles::SourceFile> ReadEngineAndEditor() {
    return ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Editor", "Events", "Math", "Platform", "RenderingComponents",
                        "Resources", "Shaders", "Systems"});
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

TEST(CodeStyle, NoClassIsAFriendOfAnother) {
    for (const auto& file : ReadEngineAndEditor()) {
        file.Forbid(R"(\bfriend (class|struct)\b)",
                    "Give the thing to the class that owns it, or make what is asked a public function that is safe for anyone to call.");
    }
}
