// End-to-end: runs the real applications (the editor, and the game without it) for a moment.

#include "Core/App/Engine.h"
#include "Core/Log.h"
#include "Support/GlfwInput.h"
#include "Support/GpuTest.h"
#include "Support/LogTesting.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/OctreeLocation.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/Reflection/Registration.h"
#include "Core/TransformUtils.h"
#include "Core/App/Game.h"
#include "Core/Factories/LightFactory.h"
#include "Core/App/GameLogic.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Editor/EditorApplication.h"
#include "Editor/EditorEvents.h"
#include "Editor/Resources/OpenScene.h"
#include "Platform/Paths.h"
#include "DataStructures/Octree.h"
#include "Platform/Profiler.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/SimulationSettings.h"

#include "imgui.h"

#include <gmock/gmock.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <thread>
#include <vector>

using testing::IsEmpty;

namespace {

// The base fixture is only used to check that there is a GPU: the applications make their own window and device.
class ApplicationTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Log::Clear();
        // The layout saved by a previous run must not affect this one.
        RemoveLayout();
    }

    void TearDown() override {
        // Before the log is cleared: it fails the test for what the validation layer said to the device of the application.
        GpuTest::TearDown();
        Log::Clear();
        RemoveLayout();
    }

    static void RemoveLayout() {
        std::error_code error{};
        std::filesystem::remove(Paths::GetExecutableDirectory() / "editor_layout.ini", error);
    }

    // Runs the main loop until duration has passed. Closing a window is one of the few GLFW operations allowed from any thread.
    template<typename Application>
    static void Run(Application& application, const std::chrono::milliseconds duration = std::chrono::milliseconds{700}) {
        auto* const window{application.GetEngine().GetWindow().GetGLFWWindow()};
        ASSERT_NE(window, nullptr);
        const std::jthread closer{[window, duration] {
            std::this_thread::sleep_for(duration);
            glfwSetWindowShouldClose(window, GLFW_TRUE);
            glfwPostEmptyEvent();
        }};
        application.Run();
    }

    // What the last frame drew in the view of the application: the image of its main framebuffer.
    template<typename Application>
    static PixelImage ReadView(Application& application) {
        auto& engine{application.GetEngine()};
        // Not null: nothing removes the main framebuffer.
        const auto* const framebuffer{engine.GetFramebuffers().Get(engine.GetMainFramebuffer())};
        return ReadPixels(framebuffer->GetColorImage(), engine.GetDevice());
    }

    // Whether the color is visible in the view.
    template<typename Application, typename Predicate>
    static bool IsColorVisible(Application& application, Predicate predicate) {
        return ReadView(application).Count(predicate) > 100;
    }

    // The default scene has a red cube and a blue pillar.
    template<typename Application>
    static bool IsDefaultSceneVisible(Application& application) {
        return IsColorVisible(application, [](const Pixel& pixel) { return pixel.R > 60 && pixel.R > 2 * pixel.G && pixel.R > 2 * pixel.B; }) &&
               IsColorVisible(application, [](const Pixel& pixel) { return pixel.B > 60 && pixel.B > 2 * pixel.R; });
    }
};

}

TEST_F(ApplicationTest, RunsTheDefaultSceneWithoutProblems) {
    {
        EditorApplication editor{};
        Run(editor);
        EXPECT_TRUE(IsDefaultSceneVisible(editor));
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
}

TEST_F(ApplicationTest, EverySystemRunsEachFrame) {
    {
        EditorApplication editor{};
        Run(editor);
    }
    for (const auto* const scope : {"Pick Request", "EditorCam", "Physics", "Cloth meshes", "Transform", "Directional Light", "Projection", "Spatial", "Cleanup", "GPU scene update", "GUI Begin", "Renderer", "Picking", "GUI Draw", "GUI Render",
                                    "Present", "Scene pass (CPU)", "Shadow pass (CPU)", "Debug pass (CPU)", "Renderer (GPU)"}) {
        const auto& entries{Profiler::GetEntries()};
        EXPECT_NE(std::ranges::find(entries, scope, &ProfilerEntry::Name), entries.end()) << scope;
    }
}

TEST_F(ApplicationTest, LoadsTheModelGivenOnTheCommandLine) {
    const TempDirectory directory{};
    const TestAssets::GltfQuads model{.Nodes = R"({"name": "Quad", "mesh": 0, "translation": [0, 0, -5]},
                                                 {"name": "Other", "mesh": 0, "translation": [2, 1, -8]})",
                                      .RootNodes = "0, 1",
                                      .Materials = R"({"pbrMetallicRoughness": {"baseColorFactor": [0, 1, 0, 1]}})"};
    {
        EditorApplication editor{directory.Write("model.gltf", model.ToJson()).string()};
        Run(editor);
        EXPECT_TRUE(IsColorVisible(editor, [](const Pixel& pixel) { return pixel.G > 100 && pixel.R < 60 && pixel.B < 60; }));
        EXPECT_FALSE(IsDefaultSceneVisible(editor));
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_FALSE(LogTesting::HasMessage(LogLevel::Warning, "Falling back"));
}

TEST_F(ApplicationTest, FallsBackToTheDefaultScene) {
    {
        EditorApplication editor{"this_model_does_not_exist.obj"};
        Run(editor, std::chrono::milliseconds{300});
        EXPECT_TRUE(IsDefaultSceneVisible(editor));
    }
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Error, "this_model_does_not_exist.obj"));
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Warning, "Falling back to the default scene"));
    EXPECT_EQ(LogTesting::Messages(LogLevel::Error).size(), 1u) << "the default scene must load";
}

TEST_F(ApplicationTest, CanBeStartedAgain) {
    for (int i{0}; i < 2; ++i) {
        EditorApplication editor{};
        Run(editor, std::chrono::milliseconds{200});
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
}

TEST_F(ApplicationTest, ClosesImmediatelyWhenAsked) {
    EditorApplication editor{};
    glfwSetWindowShouldClose(editor.GetEngine().GetWindow().GetGLFWWindow(), GLFW_TRUE);
    EXPECT_NO_FATAL_FAILURE(editor.Run());
}

TEST_F(ApplicationTest, SavesTheEditorLayoutNextToTheExecutable) {
    {
        EditorApplication editor{};
        Run(editor);
    }
    EXPECT_TRUE(std::filesystem::is_regular_file(Paths::GetExecutableDirectory() / "editor_layout.ini"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Engine
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(ApplicationTest, TheMouseButtonEventsLastOneFrame) {
    Engine engine{};
    auto* const window{engine.GetWindow().GetGLFWWindow()};
    engine.BeginFrame();
    const auto& events{engine.GetRegistry().ctx().get<InputState>().MouseButtonEvents};
    EXPECT_THAT(events, IsEmpty());
    GlfwInput::PressMouse(window, GLFW_MOUSE_BUTTON_LEFT);
    GlfwInput::ReleaseMouse(window, GLFW_MOUSE_BUTTON_LEFT);
    EXPECT_THAT(events, IsEmpty()) << "not in the middle of glfwPollEvents()";
    engine.BeginFrame();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].Action, GLFW_PRESS);
    EXPECT_EQ(events[1].Action, GLFW_RELEASE);
    engine.BeginFrame();
    EXPECT_THAT(events, IsEmpty());
}

TEST_F(ApplicationTest, TheWheelIsSummedForOneFrame) {
    Engine engine{};
    auto* const window{engine.GetWindow().GetGLFWWindow()};
    engine.BeginFrame();
    const auto& input{engine.GetRegistry().ctx().get<InputState>()};
    GlfwInput::Scroll(window, 1.0);
    GlfwInput::Scroll(window, 2.5);
    EXPECT_FLOAT_EQ(input.ScrollDelta, 0.f) << "not in the middle of glfwPollEvents()";
    engine.BeginFrame();
    EXPECT_FLOAT_EQ(input.ScrollDelta, 3.5f);
    engine.BeginFrame();
    EXPECT_FLOAT_EQ(input.ScrollDelta, 0.f);
}

TEST_F(ApplicationTest, TheSimulationAdvancesInFixedSteps) {
    Engine engine{};
    auto& context{engine.GetRegistry().ctx()};
    const auto& frameTime{context.get<const FrameTime>()};
    glfwSetTime(100.0);
    engine.BeginFrame();
    // 3.6 steps: not on the edge of 3, the timer of GLFW is not exact.
    glfwSetTime(100.06);
    engine.BeginFrame();
    EXPECT_NEAR(frameTime.DeltaSeconds, 0.06f, 1e-3f);
    EXPECT_EQ(frameTime.FixedSteps, 3u);

    context.get<SimulationSettings>().IsPaused = true;
    glfwSetTime(100.11);
    engine.BeginFrame();
    EXPECT_EQ(frameTime.FixedSteps, 0u);
    EXPECT_NEAR(frameTime.DeltaSeconds, 0.05f, 1e-3f) << "the real time goes on";
}

TEST_F(ApplicationTest, TheEngineAloneKeepsNoOctree) {
    Engine engine{};
    engine.LoadScene({});
    engine.BeginFrame();
    engine.Simulate();
    const auto& registry{engine.GetRegistry()};
    EXPECT_EQ(registry.ctx().find<Octree>(), nullptr) << "only the editor queries it";
    EXPECT_TRUE(registry.view<OctreeLocation>().empty());
}

// ---------------------------------------------------------------------------------------------------------------------
// Scene files. See Docs/Serialization.md.
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// Whose view the shadow maps are drawn from: also a light that is not there any more.
std::vector<entt::entity> LightsWithShadows(const entt::registry& registry) {
    std::vector<entt::entity> lights{};
    for (const auto [entity, target] : registry.view<const RenderTarget>().each()) {
        if (target.Layers.Contains(RenderLayer::ShadowCasters)) {
            lights.push_back(target.Viewpoint);
        }
    }
    return lights;
}

std::multiset<std::string> NamesOf(const entt::registry& registry) {
    std::multiset<std::string> names{};
    for (const auto [entity, name] : registry.view<const Name>().each()) {
        names.insert(name.Value);
    }
    return names;
}

}

TEST_F(ApplicationTest, ASavedSceneIsOpenedInPlaceOfTheOther) {
    const TempDirectory directory{};
    const auto path{directory.Path() / "Level.scene"};
    Engine engine{};
    engine.LoadScene({});
    auto& registry{engine.GetRegistry()};
    const auto names{NamesOf(registry)};
    const auto meshCount{engine.GetAssets().Meshes.GetCount()};
    ASSERT_TRUE(engine.SaveScene(path));
    registry.emplace<Name>(registry.create(), "Added after saving");
    // Twice: what the first one made goes too.
    for (int i{0}; i < 2; ++i) {
        ASSERT_TRUE(engine.OpenScene(path));
        EXPECT_EQ(NamesOf(registry), names);
        EXPECT_EQ(registry.view<MeshNode>().size(), 5u);
        EXPECT_EQ(engine.GetAssets().Meshes.GetCount(), meshCount);
        engine.BeginFrame();
        engine.Simulate();
        engine.Render();
        engine.EndFrame();
        EXPECT_EQ(LightsWithShadows(registry), std::vector{registry.view<const DirectionalLight>().front()});
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
}

TEST_F(ApplicationTest, AnotherSunHasTheShadowsOfTheOneThatWasTakenAway) {
    Game game{};
    auto& registry{game.GetEngine().GetRegistry()};
    const auto run{[&game] {
        glfwSetWindowShouldClose(game.GetEngine().GetWindow().GetGLFWWindow(), GLFW_FALSE);
        Run(game, std::chrono::milliseconds{200});
    }};
    run();
    const auto before{ReadView(game)};
    const auto sun{registry.view<const DirectionalLight>().front()};
    const auto light{registry.get<const DirectionalLight>(sun)};
    const auto transform{registry.get<const RelativeTransform>(sun).Value};
    ASSERT_EQ(LightsWithShadows(registry), std::vector{sun});

    // As from the inspector: the entity stays, without its light.
    registry.remove<DirectionalLight>(sun);
    run();
    EXPECT_THAT(LightsWithShadows(registry), IsEmpty()) << "nothing is drawn for a light that is not there";

    const auto other{registry.create()};
    LightFactory::AddDirectionalLight(registry, other);
    registry.replace<DirectionalLight>(other, light);
    TransformUtils::SetRelativeTransform(registry, other, transform);
    run();
    EXPECT_EQ(LightsWithShadows(registry), std::vector{other});
    EXPECT_EQ(ReadView(game).Pixels, before.Pixels) << "the same sun gives the same image, shadows included";
}

TEST_F(ApplicationTest, TheShadowsPassToTheSunThatIsLeft) {
    Engine engine{};
    engine.LoadScene({});
    auto& registry{engine.GetRegistry()};
    const auto frame{[&engine] {
        engine.BeginFrame();
        engine.Simulate();
        engine.Render();
        engine.EndFrame();
    }};
    const auto first{registry.view<const DirectionalLight>().front()};
    const auto second{registry.create()};
    LightFactory::AddDirectionalLight(registry, second);
    frame();
    EXPECT_EQ(LightsWithShadows(registry), std::vector{first});
    frame();
    EXPECT_EQ(LightsWithShadows(registry), std::vector{first}) << "it does not jump from one to the other";
    registry.destroy(first);
    frame();
    EXPECT_EQ(LightsWithShadows(registry), std::vector{second});
}

TEST_F(ApplicationTest, AFileThatIsNotASceneLeavesTheOneThatIsOpen) {
    const TempDirectory directory{};
    Engine engine{};
    engine.LoadScene({});
    const auto names{NamesOf(engine.GetRegistry())};
    EXPECT_FALSE(engine.OpenScene(directory.Write("Broken.scene", "{ not a scene")));
    EXPECT_EQ(NamesOf(engine.GetRegistry()), names);
    EXPECT_EQ(LogTesting::Messages(LogLevel::Error).size(), 1u);
}

TEST_F(ApplicationTest, TheEditorAndTheGameStartWithASceneFile) {
    const TempDirectory directory{};
    const auto path{directory.Path() / "Level.scene"};
    {
        Engine engine{};
        engine.LoadScene({});
        ASSERT_TRUE(engine.SaveScene(path));
    }
    {
        EditorApplication editor{path};
        Run(editor, std::chrono::milliseconds{400});
        EXPECT_TRUE(IsDefaultSceneVisible(editor));
        // The camera of the editor is not of the scene.
        EXPECT_TRUE(editor.GetEngine().SaveScene(path));
    }
    {
        Game game{path};
        Run(game, std::chrono::milliseconds{400});
        EXPECT_TRUE(IsDefaultSceneVisible(game));
        EXPECT_EQ(game.GetEngine().GetRegistry().view<Camera>().size(), 1u) << "its own, since the scene has none";
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
}

namespace {

// Stands in for what a game has of its own: the engine and the editor are built without it.
struct Creature {
    std::string Nickname{"Bo"};
    int32_t Courage{0};
    entt::entity Friend{entt::null};
};

}

TEST_F(ApplicationTest, AGameHasItsComponentsInTheScenesOfTheEditor) {
    const TempDirectory directory{};
    const auto path{directory.Path() / "Level.scene"};
    // As the main of a game does, before the application that loads the first scene.
    VE::Reflection::RegisterComponent<Creature>();
    {
        EditorApplication editor{};
        auto& registry{editor.GetEngine().GetRegistry()};
        const auto cat{registry.create()};
        const auto dog{registry.create()};
        registry.emplace<Creature>(cat, Creature{.Nickname = "Cat", .Courage = -3});
        registry.emplace<Creature>(dog, Creature{.Nickname = "Dog", .Courage = 5, .Friend = cat});
        ASSERT_TRUE(editor.GetEngine().SaveScene(path));
    }
    const auto check{[](const entt::registry& registry) {
        ASSERT_EQ(registry.view<const Creature>().size(), 2u);
        for (const auto [entity, creature] : registry.view<const Creature>().each()) {
            if (creature.Nickname == "Dog") {
                EXPECT_EQ(creature.Courage, 5);
                ASSERT_TRUE(registry.valid(creature.Friend));
                EXPECT_EQ(registry.get<const Creature>(creature.Friend).Nickname, "Cat");
            }
        }
    }};
    {
        EditorApplication editor{path};
        check(editor.GetEngine().GetRegistry());
    }
    {
        Game game{path};
        check(game.GetEngine().GetRegistry());
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
    entt::meta_reset<Creature>();
}

namespace {

// A system of that game: the creatures climb, one unit in a step of the simulation.
void UpdateCreatures(entt::registry& registry) {
    const auto steps{static_cast<float>(registry.ctx().get<const FrameTime>().FixedSteps)};
    for (const auto creature : registry.view<const Creature, const RelativeTransform>()) {
        auto transform{registry.get<const RelativeTransform>(creature).Value};
        transform.Position.y += steps;
        TransformUtils::SetRelativeTransform(registry, creature, transform);
    }
}

GameLogic StartCreatures(Engine&) {
    return UpdateCreatures;
}

// How high the creatures of the scene are, in the world: it is computed in the frame in which they move.
float GetHeight(const entt::registry& registry) {
    const auto creatures{registry.view<const Creature, const WorldTransform>()};
    return creatures.get<const WorldTransform>(creatures.front()).Value.Position.y;
}

}

TEST_F(ApplicationTest, AGameRunsItsSystemsInTheEditorAsInTheGame) {
    const TempDirectory directory{};
    const auto path{directory.Path() / "Level.scene"};
    VE::Reflection::RegisterComponent<Creature>();
    {
        EditorApplication editor{{}, StartCreatures};
        auto& registry{editor.GetEngine().GetRegistry()};
        const auto creature{registry.create()};
        registry.emplace<Creature>(creature);
        TransformUtils::AddTransform(registry, creature, Transform{});
        ASSERT_TRUE(editor.GetEngine().SaveScene(path));

        Run(editor, std::chrono::milliseconds{200});
        EXPECT_FLOAT_EQ(GetHeight(registry), 0.f) << "the scene is edited first";

        registry.ctx().get<SimulationSettings>().IsPaused = false;
        glfwSetWindowShouldClose(editor.GetEngine().GetWindow().GetGLFWWindow(), GLFW_FALSE);
        Run(editor, std::chrono::milliseconds{300});
        EXPECT_GE(GetHeight(registry), 3.f);

        editor.GetEngine().GetDispatcher().enqueue<EditorEvents::StopRequestedEvent>();
        glfwSetWindowShouldClose(editor.GetEngine().GetWindow().GetGLFWWindow(), GLFW_FALSE);
        Run(editor, std::chrono::milliseconds{200});
        EXPECT_FLOAT_EQ(GetHeight(registry), 0.f) << "as it was before Play";
        EXPECT_TRUE(IsDefaultSceneVisible(editor)) << "with its meshes";
    }
    {
        Game game{path, StartCreatures};
        Run(game, std::chrono::milliseconds{300});
        EXPECT_GE(GetHeight(game.GetEngine().GetRegistry()), 3.f);
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
    entt::meta_reset<Creature>();
}

TEST_F(ApplicationTest, AProgramWithoutTheComponentsOfTheGameOpensItsScenes) {
    const TempDirectory directory{};
    const auto path{directory.Write("Level.scene", R"({"Version": 1, "Entities": [
        {"Id": 0, "Components": {"Name": {"Value": "Dog"}, "Creature": {"Nickname": "Dog", "Courage": 5}}}]})")};
    Game game{path};
    EXPECT_EQ(NamesOf(game.GetEngine().GetRegistry()), std::multiset<std::string>{"Dog"});
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 1u);
}

TEST_F(ApplicationTest, TheEditorSavesAndOpensWhatTheUserAsks) {
    const TempDirectory directory{};
    const auto path{directory.Path() / "Scenes" / "Level.scene"};
    EditorApplication editor{};
    auto& registry{editor.GetEngine().GetRegistry()};
    auto& dispatcher{editor.GetEngine().GetDispatcher()};
    const auto names{NamesOf(registry)};
    dispatcher.enqueue<EditorEvents::SaveSceneRequestedEvent>({path});
    Run(editor, std::chrono::milliseconds{200});
    EXPECT_TRUE(std::filesystem::is_regular_file(path));
    EXPECT_EQ(registry.ctx().get<OpenScene>().Path, path) << "the next time it is saved there";

    registry.emplace<Name>(registry.create(), "Added after saving");
    registry.ctx().get<SimulationSettings>().IsPaused = false;
    dispatcher.enqueue<EditorEvents::OpenSceneRequestedEvent>({path});
    glfwSetWindowShouldClose(editor.GetEngine().GetWindow().GetGLFWWindow(), GLFW_FALSE);
    Run(editor, std::chrono::milliseconds{300});
    EXPECT_EQ(NamesOf(registry), names);
    EXPECT_TRUE(registry.ctx().get<SimulationSettings>().IsPaused);
    EXPECT_TRUE(IsDefaultSceneVisible(editor));
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
}

TEST_F(ApplicationTest, ASceneThatIsBrokenIsNotTheOneThatIsSaved) {
    const TempDirectory directory{};
    EditorApplication editor{directory.Write("Broken.scene", "{ not a scene")};
    EXPECT_TRUE(editor.GetEngine().GetRegistry().ctx().get<OpenScene>().Path.empty()) << "saving would write the default scene over it";
}

TEST_F(ApplicationTest, TheGameIsSeenFromTheCameraOfTheScene) {
    const TempDirectory directory{};
    const auto path{directory.Path() / "Level.scene"};
    {
        Engine engine{};
        engine.LoadScene({});
        auto& registry{engine.GetRegistry()};
        const auto camera{registry.create()};
        TransformUtils::AddTransform(registry, camera, Transform{glm::vec3{0.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f})});
        CameraFactory::AddCamera(registry, camera);
        ASSERT_TRUE(engine.SaveScene(path));
    }
    Game game{path};
    Run(game, std::chrono::milliseconds{400});
    EXPECT_FALSE(IsDefaultSceneVisible(game)) << "it looks the other way";
    EXPECT_EQ(game.GetEngine().GetRegistry().view<Camera>().size(), 1u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Without the editor
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(ApplicationTest, TheGameRunsWithoutTheEditor) {
    {
        Game game{};
        Run(game);
        EXPECT_EQ(ImGui::GetCurrentContext(), nullptr);
        EXPECT_TRUE(IsDefaultSceneVisible(game));
    }
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
    EXPECT_FALSE(std::filesystem::exists(Paths::GetExecutableDirectory() / "editor_layout.ini"));
}

TEST_F(ApplicationTest, TheViewOfTheGameFillsTheWindow) {
    Game game{};
    auto* const window{game.GetEngine().GetWindow().GetGLFWWindow()};
    glfwSetWindowSize(window, 900, 600);
    Run(game, std::chrono::milliseconds{400});
    int width{}, height{};
    glfwGetFramebufferSize(window, &width, &height);
    const auto view{ReadView(game)};
    EXPECT_EQ(view.Width, width);
    EXPECT_EQ(view.Height, height);
}

TEST_F(ApplicationTest, TheGameLoadsTheModelGivenOnTheCommandLine) {
    const TempDirectory directory{};
    const TestAssets::GltfQuads model{.Nodes = R"({"name": "Quad", "mesh": 0, "translation": [0, 0, -5]})",
                                      .Materials = R"({"pbrMetallicRoughness": {"baseColorFactor": [0, 1, 0, 1]}})"};
    Game game{directory.Write("model.gltf", model.ToJson()).string()};
    Run(game, std::chrono::milliseconds{400});
    EXPECT_TRUE(IsColorVisible(game, [](const Pixel& pixel) { return pixel.G > 100 && pixel.R < 60 && pixel.B < 60; }));
}
