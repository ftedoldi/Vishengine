// The architectural rules that can be checked by reading the source code. The include of a forbidden header, or a call that hides a
// dependency between systems, fails here rather than being noticed much later.

#include "Support/SourceFiles.h"

#include <gtest/gtest.h>

#include <regex>
#include <string>

using SourceFiles::ReadFolder;
using SourceFiles::ReadFolders;
using SourceFiles::ReadSystems;

TEST(Architecture, SystemsDoNotKnowEachOther) {
    const auto files{ReadSystems()};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "(Editor/|Debug/)?Systems/[^"]*")", "Systems communicate through components and resources.");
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
        file.Forbid(R"(#include "Core/App/[^"]*")", "Systems do not depend on what runs them.");
        file.Forbid(R"(#include "(imgui|ImGuizmo)[^"]*")", "The state of the user interface is a resource.");
    }
}

TEST(Architecture, TheEngineDoesNotKnowTheEditor) {
    const auto files{ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Debug", "Events", "Math", "Physics", "Platform",
                                  "RenderingComponents", "Resources", "Shaders", "Systems", "Threading"})};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "Editor/[^"]*")", "An application can do without the editor.");
        file.Forbid(R"(#include [<"](imgui|ImGuizmo)[^">]*[>"])", "Only the editor has a user interface.");
    }
}

// The debug code reads what the game publishes; the game does not know it, and can do without it. See Docs/Rendering.md.
TEST(Architecture, TheGameDoesNotKnowTheDebugCode) {
    const auto files{ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Events", "Math", "Physics", "Platform",
                                  "RenderingComponents", "Resources", "Shaders", "Systems", "Threading"})};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        // What runs the pipeline puts the debug part in it.
        if (file.Path.parent_path().filename() == "App") {
            continue;
        }
        file.Forbid(R"(#include "Debug/[^"]*")", "The debug code reads the game, not the other way: publish what it needs as data.");
    }
}

TEST(Architecture, OnlyThePlatformSpeaksVulkan) {
    const std::string vulkanName{R"(\b(Vk[A-Z]\w*|VK_[A-Z0-9_]+|vk[A-Z]\w*)\b|#include [<"]vulkan/)"};
    const auto engine{ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Events", "Math", "Physics", "RenderingComponents",
                                   "Resources", "Shaders", "Systems", "Threading"})};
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

TEST(Architecture, ThePlatformDoesNotKnowTheEngine) {
    const auto files{ReadFolder("Platform")};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "(?!Platform/|Shaders/|Core/Log\.h")[^"/]+/[^"]*")", "It is what the rest stands on: only the log, and what the shaders and C++ share.");
    }
}

TEST(Architecture, TheThreadsDoNotKnowWhatTheyRun) {
    const auto files{ReadFolder("Threading")};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        file.Forbid(R"(#include "(?!Threading/|ThreadPool\.h")[^"]*")", "Everything may share its loops: the threads stand below all the rest.");
    }
}

TEST(Architecture, OnlyTheSceneFilesKnowTheirLibrary) {
    const auto files{ReadFolders({"AssetStores", "Camera", "Components", "Core", "Debug", "Editor", "Platform", "Resources", "Systems"})};
    ASSERT_FALSE(files.empty());
    for (const auto& file : files) {
        if (file.Path.parent_path().filename() != "Serialization") {
            file.Forbid(R"(yyjson)", "A scene is written and read by Core/Serialization/: the rest does not know that it is JSON.");
        }
    }
}

// See Docs/Reflection.md: a new component, of the engine or of a game, must ask for no change here.
TEST(Architecture, WhoReadsTheDescriptionsDoesNotKnowTheTypes) {
    auto files{ReadFolder("Core/Serialization")};
    ASSERT_FALSE(files.empty());
    for (const auto* const path : {"Editor/Panels/Inspector.cpp", "Editor/Panels/Inspector.h", "Editor/Panels/FieldWidgets.cpp", "Editor/Panels/FieldWidgets.h",
                                   "Editor/Panels/SceneSettingsPanel.cpp", "Editor/Panels/SceneSettingsPanel.h"}) {
        files.push_back(SourceFiles::ReadFile(path));
        ASSERT_FALSE(files.back().Text.empty()) << path;
    }
    for (const auto& file : files) {
        file.Forbid(R"(#include "Core/Reflection/(Registration|TypeReader|EngineReflection)\.h")", "Only who knows a type registers it.");
        // The two that say what is in a scene, and in which order.
        file.Forbid(R"(#include "(Resources|Components)/(?!NotSavedTag\.h|Relationship\.h)[^"]*")", "It works with every type that is registered: ask its description.");
    }
}

// A game has the engine in it: see Docs/Game.md.
TEST(Architecture, TheBuildMayBeAPartOfAnother) {
    for (const auto* const path : {"CMakeLists.txt", "CMake/PrepareApplication.cmake", "Tests/CMakeLists.txt", "Sandbox/Vulkan/CMakeLists.txt"}) {
        auto file{SourceFiles::ReadFile(path)};
        ASSERT_FALSE(file.Text.empty()) << path;
        // The assets are the ones of the project that is built, on purpose.
        file.Text = std::regex_replace(file.Text, std::regex{R"(set\(VISHENGINE_RESOURCE_ROOT[^\n]*)"}, "");
        file.Forbid(R"(CMAKE_(SOURCE|BINARY)_DIR)", "It is the folder of the game when a game has the engine in it: use PROJECT_SOURCE_DIR and PROJECT_BINARY_DIR.");
    }
}

TEST(Architecture, TheDocumentsThatTheCodeNamesAreThere) {
    const auto files{ReadFolders({"AssetStores", "Camera", "Components", "Coordinates", "Core", "DataStructures", "Debug", "Editor", "Events", "Math", "Physics",
                                  "Platform", "RenderingComponents", "Resources", "Shaders", "Systems", "Tests", "Threading"})};
    ASSERT_FALSE(files.empty());
    // A comment may name a section too, before the document: "Several threads" in Docs/Physics.md.
    const std::regex reference{R"re((?:"([^"\n]+)"\s+in[\s*]+)?(Docs/\w+\.md))re"};
    for (const auto& file : files) {
        for (std::sregex_iterator it{file.Text.begin(), file.Text.end(), reference}; it != std::sregex_iterator{}; ++it) {
            const auto document{SourceFiles::ReadFile(it->str(2))};
            EXPECT_FALSE(document.Text.empty()) << file.Path.string() << ": there is no " << it->str(2);
            EXPECT_TRUE(document.Text.contains("# " + it->str(1))) << file.Path.string() << ": " << it->str(2) << " has no section " << it->str(1);
        }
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
    for (const auto* const folder : {"Components", "Resources", "Editor/Components", "Editor/Resources", "Debug/Components"}) {
        const auto files{ReadFolder(folder)};
        ASSERT_FALSE(files.empty());
        for (const auto& file : files) {
            file.Forbid(R"(#include "(Systems/|Editor/(?!Components/|Resources/))[^"]*")", "Data does not know who uses it.");
            file.Forbid(R"(\bvirtual\b|entt::registry\s*[*&]|std::(move_only_)?function)", "Data has no behavior and does not refer to the registry.");
            file.Forbid(R"(shared_ptr|unique_ptr|#include "AssetStores/(?!Handle\.h|\w+Asset\.h))", "Data refers to the assets with handles, and does not know the stores.");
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
            // TransformReflection registers the transform with operations that go through TransformUtils.
            if (name == "TransformUtils" || name == "TransformSystem" || name == "TransformReflection") {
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
        file.Forbid(R"(#include [<"](entt/|Components/|Resources/|Systems/|Core/))",
                    "The particles are not entities: the solver only knows its arrays, and the threads that share its loops.");
    }
}

TEST(Architecture, OnlyThePhysicsMakesTheBodies) {
    const auto files{ReadFolders({"AssetStores", "Camera", "Core", "Editor", "RenderingComponents", "Systems"})};
    for (const auto& file : files) {
        if (file.Path.stem() != "PhysicsSystem") {
            file.Forbid(R"(emplace\w*<\s*ParticleBody\s*>)", "Add a Rope (with PhysicsFactory): PhysicsSystem makes its particles, and their ParticleBody.");
        }
        if (file.Path.stem() != "PhysicsEffectsSystem") {
            file.Forbid(R"(emplace\w*<\s*EffectBody\s*>)", "Add a Rope and a PhysicsEffectTag: PhysicsEffectsSystem makes its particles, and their EffectBody.");
        }
    }
}

// The colliders go one way: from the simulation, which the game reads, to the effects, which are only seen. See Docs/Physics.md.
TEST(Architecture, TheSimulationDoesNotKnowTheEffects) {
    auto systems{0};
    for (const auto& file : ReadFolder("Systems")) {
        if (file.Path.stem() == "PhysicsSystem") {
            ++systems;
            file.Forbid(R"(#include "(Physics/Gpu/|Platform/|Components/Physics/EffectBody|Resources/PhysicsEffectsState)[^"]*")", "The effects read what the simulation publishes, not the other way.");
        }
    }
    EXPECT_EQ(systems, 2) << "its header and its source";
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
