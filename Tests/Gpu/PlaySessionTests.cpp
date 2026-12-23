// The game that is played in the editor: when it runs, what it hears, and when it ends. Without the panels, which only ask for it.

#include "Support/GlfwInput.h"
#include "Support/GpuTest.h"

#include "Components/Name.h"
#include "Core/App/Engine.h"
#include "Core/App/GameLogic.h"
#include "Editor/EditorSelection.h"
#include "Editor/PlaySession.h"
#include "Editor/Resources/SceneBeforePlay.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Resources/FrameTime.h"
#include "Resources/InputState.h"
#include "Resources/SimulationSettings.h"

#include <GLFW/glfw3.h>
#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using testing::ElementsAre;
using testing::IsEmpty;

namespace {

// What a game did: it outlives the game, to be read after its end.
struct GameDiary {
    int Starts{0};
    int Ends{0};
    std::vector<uint32_t> StepsOfFrames{};
    InputState LastInput{};
};

// Stands in for the systems of a game that have a state.
class DiaryKeeper {
public:
    explicit DiaryKeeper(GameDiary& diary) : _diary{&diary} { ++diary.Starts; }

    ~DiaryKeeper() { ++_diary->Ends; }

    DiaryKeeper(const DiaryKeeper&) = delete;

    DiaryKeeper& operator=(const DiaryKeeper&) = delete;

    void Update(const entt::registry& registry) const {
        _diary->StepsOfFrames.push_back(registry.ctx().get<const FrameTime>().FixedSteps);
        _diary->LastInput = registry.ctx().get<const InputState>();
    }

private:
    GameDiary* _diary;
};

GameStart KeepDiary(GameDiary& diary) {
    return [&diary](Engine&) -> GameLogic {
        return [keeper = std::make_unique<DiaryKeeper>(diary)](const entt::registry& registry) { keeper->Update(registry); };
    };
}

// An engine without a scene, and the part of the frame of the editor that is of the game.
class PlaySessionTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        App = std::make_unique<Engine>();
        auto& context{App->GetRegistry().ctx()};
        context.emplace<ScenePanelInputState>(ScenePanelInputState{.IsHovered = true, .HasKeyboard = true, .Position = {100.f, 50.f}, .Size = {400.f, 300.f}});
        context.emplace<SceneBeforePlay>();
        context.get<SimulationSettings>().IsPaused = true;
        glfwSetTime(100.0);
        App->BeginFrame();
    }

    void TearDown() override {
        App.reset();
        GpuTest::TearDown();
    }

    // As many steps of the simulation as asked, while it is not paused.
    void Frame(PlaySession& session, const int steps = 1) {
        _seconds += steps / 60.0 + 1.e-4;
        glfwSetTime(_seconds);
        App->BeginFrame();
        session.Update();
    }

    std::vector<std::string> SortedNames() {
        std::vector<std::string> names{};
        for (const auto [entity, name] : App->GetRegistry().view<const Name>().each()) {
            names.push_back(name.Value);
        }
        std::ranges::sort(names);
        return names;
    }

    SimulationSettings& Settings() { return App->GetRegistry().ctx().get<SimulationSettings>(); }

    GLFWwindow* Window() { return App->GetWindow().GetGLFWWindow(); }

    std::unique_ptr<Engine> App{};
    GameDiary Diary{};

private:
    double _seconds{100.0};
};

}

TEST_F(PlaySessionTest, TheGameStartsWithTheSimulation) {
    PlaySession session{*App, KeepDiary(Diary)};
    Frame(session);
    EXPECT_EQ(Diary.Starts, 0) << "the scene is edited first";
    Settings().IsPaused = false;
    Frame(session, 1);
    Frame(session, 2);
    EXPECT_EQ(Diary.Starts, 1);
    EXPECT_THAT(Diary.StepsOfFrames, ElementsAre(1u, 2u));
}

TEST_F(PlaySessionTest, TheGameIsPausedWithTheSimulation) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().IsPaused = false;
    Frame(session);
    Settings().IsPaused = true;
    Frame(session);
    EXPECT_EQ(Diary.StepsOfFrames.size(), 1u);
    Settings().PendingSteps = 1;
    Frame(session);
    Frame(session);
    EXPECT_THAT(Diary.StepsOfFrames, ElementsAre(1u, 1u)) << "one step asked by hand is one frame of the game";
    Settings().IsPaused = false;
    Frame(session);
    EXPECT_EQ(Diary.StepsOfFrames.size(), 3u);
    EXPECT_EQ(Diary.Starts, 1) << "it goes on";
}

TEST_F(PlaySessionTest, AStepStartsTheGameToo) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().PendingSteps = 1;
    Frame(session);
    EXPECT_EQ(Diary.Starts, 1);
    EXPECT_THAT(Diary.StepsOfFrames, ElementsAre(1u));
}

TEST_F(PlaySessionTest, TheGameRunsInTheFramesWithoutSteps) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().IsPaused = false;
    Frame(session, 0);
    EXPECT_THAT(Diary.StepsOfFrames, ElementsAre(0u)) << "a key pressed in such a frame would be lost";
}

TEST_F(PlaySessionTest, AnotherSceneIsAnotherGame) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().IsPaused = false;
    Frame(session);
    session.End();
    EXPECT_EQ(Diary.Ends, 1);
    EXPECT_TRUE(Settings().IsPaused) << "it is edited first";
    Settings().IsPaused = false;
    Frame(session);
    EXPECT_EQ(Diary.Starts, 2);
}

TEST_F(PlaySessionTest, StopGoesBackToTheSceneAsItWasBeforePlay) {
    auto& registry{App->GetRegistry()};
    registry.emplace<Name>(registry.create(), "Cat");
    const auto dog{registry.create()};
    registry.emplace<Name>(dog, "Dog");
    EditorSelection::Select(registry, dog);
    // A game that changes one, destroys the other, and makes a third one.
    PlaySession session{*App, [](Engine& engine) -> GameLogic {
        engine.GetRegistry().emplace<Name>(engine.GetRegistry().create(), "Made by the game");
        return [](entt::registry& scene) {
            for (const auto [entity, name] : scene.view<Name>().each()) {
                if (name.Value == "Cat") {
                    scene.destroy(entity);
                } else {
                    name.Value += "!";
                }
            }
        };
    }};
    for (int i{0}; i < 2; ++i) {
        Settings().IsPaused = false;
        Frame(session);
        EXPECT_TRUE(registry.ctx().get<const SceneBeforePlay>().Copy.has_value());
        EXPECT_THAT(SortedNames(), ElementsAre("Dog!", "Made by the game!"));
        session.Stop();
        EXPECT_THAT(SortedNames(), ElementsAre("Cat", "Dog"));
        EXPECT_FALSE(registry.ctx().get<const SceneBeforePlay>().Copy.has_value());
        EXPECT_TRUE(Settings().IsPaused);
        const auto selected{EditorSelection::GetSelected(registry)};
        ASSERT_TRUE(registry.valid(selected));
        EXPECT_EQ(registry.get<const Name>(selected).Value, "Dog") << "the same is edited again";
    }
}

TEST_F(PlaySessionTest, StopDoesNothingWhileTheSceneIsEdited) {
    auto& registry{App->GetRegistry()};
    const auto cat{registry.create()};
    registry.emplace<Name>(cat, "Cat");
    PlaySession session{*App, KeepDiary(Diary)};
    session.Stop();
    EXPECT_TRUE(registry.valid(cat));
    EXPECT_EQ(Diary.Ends, 0);
}

TEST_F(PlaySessionTest, WhatTheGameMadeIsNotSelectedAfterStop) {
    auto& registry{App->GetRegistry()};
    registry.emplace<Name>(registry.create(), "Cat");
    PlaySession session{*App, {}};
    Settings().IsPaused = false;
    Frame(session);
    const auto made{registry.create()};
    registry.emplace<Name>(made, "Made while it is played");
    EditorSelection::Select(registry, made);
    session.Stop();
    EXPECT_EQ(EditorSelection::GetSelected(registry), entt::entity{entt::null});
    EXPECT_THAT(SortedNames(), ElementsAre("Cat"));
}

TEST_F(PlaySessionTest, TheGameEndsWithTheSession) {
    {
        PlaySession session{*App, KeepDiary(Diary)};
        Settings().IsPaused = false;
        Frame(session);
        EXPECT_EQ(Diary.Ends, 0);
    }
    EXPECT_EQ(Diary.Ends, 1);
}

TEST_F(PlaySessionTest, ThereMayBeNoGame) {
    PlaySession session{*App, {}};
    Settings().IsPaused = false;
    EXPECT_NO_FATAL_FAILURE(Frame(session));
    EXPECT_NO_FATAL_FAILURE(session.End());
}

TEST_F(PlaySessionTest, TheGameHearsTheClicksInTheViewportAsInItsWindow) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().IsPaused = false;
    App->GetDispatcher().enqueue(WindowsEvents::MousePressedEvent{.Button = GLFW_MOUSE_BUTTON_LEFT, .Action = GLFW_PRESS, .XMousePosition = 130.f, .YMousePosition = 70.f});
    Frame(session);
    ASSERT_EQ(Diary.LastInput.MouseButtonEvents.size(), 1u);
    EXPECT_FLOAT_EQ(Diary.LastInput.MouseButtonEvents[0].XMousePosition, 30.f);
    EXPECT_FLOAT_EQ(Diary.LastInput.MouseButtonEvents[0].YMousePosition, 20.f);
}

TEST_F(PlaySessionTest, TheGameDoesNotHearWhatIsForThePanels) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().IsPaused = false;
    GlfwInput::Press(Window(), GLFW_KEY_W);
    Frame(session);
    EXPECT_TRUE(Diary.LastInput.IsKeyPressed(GLFW_KEY_W));

    App->GetRegistry().ctx().get<ScenePanelInputState>().IsHovered = false;
    GlfwInput::PressMouse(Window(), GLFW_MOUSE_BUTTON_LEFT);
    Frame(session);
    EXPECT_FALSE(Diary.LastInput.IsKeyPressed(GLFW_KEY_W)) << "e.g. a name that is written in the inspector";
    EXPECT_FALSE(Diary.LastInput.IsMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT));
    EXPECT_THAT(Diary.LastInput.MouseButtonEvents, IsEmpty());
}

TEST_F(PlaySessionTest, TheGameDoesNotHearTheLettersOfAText) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().IsPaused = false;
    App->GetRegistry().ctx().get<ScenePanelInputState>().HasKeyboard = false;
    GlfwInput::Press(Window(), GLFW_KEY_W);
    GlfwInput::PressMouse(Window(), GLFW_MOUSE_BUTTON_LEFT);
    Frame(session);
    EXPECT_FALSE(Diary.LastInput.IsKeyPressed(GLFW_KEY_W));
    EXPECT_TRUE(Diary.LastInput.IsMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) << "the mouse is still over the viewport";
}

TEST_F(PlaySessionTest, TheGameDoesNotHearTheKeysThatMoveTheCameraOfTheEditor) {
    PlaySession session{*App, KeepDiary(Diary)};
    Settings().IsPaused = false;
    GlfwInput::Press(Window(), GLFW_KEY_W);
    GlfwInput::PressMouse(Window(), GLFW_MOUSE_BUTTON_RIGHT);
    Frame(session);
    EXPECT_FALSE(Diary.LastInput.IsKeyPressed(GLFW_KEY_W));
    GlfwInput::ReleaseMouse(Window(), GLFW_MOUSE_BUTTON_RIGHT);
    Frame(session);
    EXPECT_TRUE(Diary.LastInput.IsKeyPressed(GLFW_KEY_W));
}
