// Console, Profiler, Content Browser and Toolbar.

#include "Editor/EditorState.h"
#include "Support/ImGuiHarness.h"
#include "Support/LogTesting.h"
#include "Support/PanelTest.h"
#include "Support/TempDirectory.h"

#include "Core/Log.h"
#include "Editor/Panels/ConsolePanel.h"
#include "Editor/Panels/ContentBrowserPanel.h"
#include "Editor/Panels/Debug/ProfilerPanel.h"
#include "Editor/Panels/ToolbarPanel.h"
#include "Editor/Resources/SceneBeforePlay.h"
#include "Resources/SimulationSettings.h"
#include "Editor/EditorEvents.h"
#include "Platform/Paths.h"
#include "Platform/Profiler.h"

#include <gmock/gmock.h>

#include <filesystem>
#include <memory>
#include <regex>
#include <string>
#include <vector>

using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;

// ---------------------------------------------------------------------------------------------------------------------
// Console
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class ConsolePanelTest : public PanelTest {
protected:
    void SetUp() override { Log::Clear(); }
    void TearDown() override { Log::Clear(); }

    static ImGuiPath Path() { return ImGuiPath{ImGuiHarness::FindWindow("Console")}; }

    // The number of rows of the log table.
    static int RowCount() {
        const auto* const log{ImGuiHarness::FindWindowContaining("##ConsoleLog")};
        auto* const table{ImGui::TableFindByID(ImGuiPath{log}.Str("##LogTable").Id())};
        return table && table->LastFrameActive >= ImGui::GetFrameCount() - 1 ? table->CurrentRow + 1 : 0;
    }

    ConsolePanel Panel{};
};

}

TEST_F(ConsolePanelTest, CanBeDrawnWithoutMessages) {
    Show(Panel);
    EXPECT_EQ(RowCount(), 0);
}

TEST_F(ConsolePanelTest, ShowsOneRowPerMessage) {
    Log::Info("info");
    Log::Warning("warning");
    Log::Error("error");
    Show(Panel);
    EXPECT_EQ(RowCount(), 3);
}

TEST_F(ConsolePanelTest, RepeatedMessagesShareARow) {
    for (int i{0}; i < 10; ++i) {
        Log::Info("again");
    }
    Show(Panel);
    EXPECT_EQ(RowCount(), 1);
}

TEST_F(ConsolePanelTest, SeverityTogglesFilterTheMessages) {
    Log::Info("info");
    Log::Warning("warning");
    Log::Error("error 1");
    Log::Error("error 2");
    Show(Panel);
    Gui.Activate(Path().Str("errors"));
    EXPECT_EQ(RowCount(), 2);
    Gui.Activate(Path().Str("warnings"));
    EXPECT_EQ(RowCount(), 1);
    Gui.Activate(Path().Str("info"));
    EXPECT_EQ(RowCount(), 0);
    Gui.Activate(Path().Str("errors"));
    EXPECT_EQ(RowCount(), 2);
}

TEST_F(ConsolePanelTest, SearchFiltersTheMessages) {
    Log::Info("Loading model");
    Log::Info("Compiling shader");
    Log::Error("Shader compilation failed");
    Show(Panel);
    Gui.EnterText(Path().Str("ConsoleSearch").Str("##search"), "SHADER");
    EXPECT_EQ(RowCount(), 2);
}

TEST_F(ConsolePanelTest, ClearEmptiesTheLog) {
    Log::Info("message");
    Show(Panel);
    Gui.Activate(Path().Str("Clear"));
    EXPECT_THAT(LogTesting::Entries(), IsEmpty());
    EXPECT_EQ(RowCount(), 0);
}

TEST_F(ConsolePanelTest, CopyAllCopiesEveryMessageIncludingHiddenOnes) {
    Log::Info("first message");
    Log::Error("second message");
    Show(Panel);
    Gui.Activate(Path().Str("errors"));
    Gui.Activate(Path().Str("Copy all"));
    EXPECT_THAT(Gui.Clipboard(), HasSubstr("] first message\n"));
    EXPECT_THAT(Gui.Clipboard(), HasSubstr("] second message\n"));
}

TEST_F(ConsolePanelTest, CopiedTimestampsAreMinutesSecondsMilliseconds) {
    Log::Info("message");
    Show(Panel);
    Gui.Activate(Path().Str("Copy all"));
    EXPECT_TRUE(std::regex_match(Gui.Clipboard(), std::regex{R"(\[\d{2,}:\d{2}\.\d{3}\] message
)"})) << Gui.Clipboard();
}

TEST_F(ConsolePanelTest, MessagesAreNotInterpretedAsFormatStrings) {
    Log::Write(LogLevel::Error, "100%s %n %d {}");
    EXPECT_NO_FATAL_FAILURE(Show(Panel));
}

TEST_F(ConsolePanelTest, ManyMessagesCanBeShown) {
    testing::internal::CaptureStdout();
    for (int i{0}; i < 5000; ++i) {
        Log::Info("message {}", i);
    }
    testing::internal::GetCapturedStdout();
    EXPECT_NO_FATAL_FAILURE(Show(Panel));
}

TEST_F(ConsolePanelTest, MessagesCanBeLoggedWhileTheConsoleIsShown) {
    Show(Panel);
    Gui.SetUI([this] {
        Log::Info("frame {}", ImGui::GetFrameCount());
        Panel.OnRender(Dispatcher, Registry);
    });
    Gui.Frame(20);
    EXPECT_EQ(LogTesting::Entries().size(), 20u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Profiler
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class ProfilerPanelTest : public PanelTest {
protected:
    ProfilerPanel Panel{};
};

}

TEST_F(ProfilerPanelTest, IsHiddenByDefault) {
    EXPECT_FALSE(Panel.IsVisible);
}

TEST_F(ProfilerPanelTest, ShowsOneRowPerEntry) {
    Profiler::Record("panel.entry", 1.f);
    Panel.IsVisible = true;
    Show(Panel);
    const auto* const table{ImGui::TableFindByID(ImGuiPath{ImGuiHarness::FindWindow("Profiler")}.Str("##ProfilerTable").Id())};
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(static_cast<std::size_t>(table->CurrentRow + 1), Profiler::GetEntries().size() + 1) << "plus the header";
}

TEST_F(ProfilerPanelTest, KeepsWorkingAfterTheHistoryIsFull) {
    Panel.IsVisible = true;
    Show(Panel);
    EXPECT_NO_FATAL_FAILURE(Gui.Frame(600));
}

// ---------------------------------------------------------------------------------------------------------------------
// Content browser
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class ContentBrowserPanelTest : public PanelTest {
protected:
    void SetUp() override {
        Dispatcher.sink<EditorEvents::ImportModelRequestedEvent>().connect<&ContentBrowserPanelTest::OnImportRequested>(this);
        Dispatcher.sink<EditorEvents::OpenSceneRequestedEvent>().connect<&ContentBrowserPanelTest::OnOpenRequested>(this);
    }

    void OnImportRequested(const EditorEvents::ImportModelRequestedEvent& event) { ImportRequests.push_back(event.ModelPath); }

    void OnOpenRequested(const EditorEvents::OpenSceneRequestedEvent& event) { OpenRequests.push_back(event.ScenePath); }

    void Start() {
        Panel = std::make_unique<ContentBrowserPanel>(Assets.Path());
        Show(*Panel);
    }

    static ImGuiWindow* Contents() { return ImGuiHarness::FindWindowContaining("##Contents"); }

    static ImGuiPath Tile(const std::filesystem::path& path) { return ImGuiPath{Contents()}.Str(Paths::ToUtf8(path).c_str()).Str("##Tile"); }

    bool HoverTile(const std::filesystem::path& path) { return Gui.Hover(Tile(path), Contents()); }

    static ImGuiPath NavigationBar() { return ImGuiPath{ImGuiHarness::FindWindow("Content Browser")}.Str("##ContentBrowserLayout"); }

    void DoubleClickTile(const std::filesystem::path& path) {
        ASSERT_TRUE(HoverTile(path)) << path;
        Gui.DoubleClick();
        // Forget the click, so that the next one is not a triple click.
        ImGui::GetIO().DeltaTime = 1.f;
        Gui.Frame(2);
        ImGui::GetIO().DeltaTime = 1.f / 60.f;
        Dispatcher.update();
    }

    TempDirectory Assets{};
    std::unique_ptr<ContentBrowserPanel> Panel{};
    std::vector<std::filesystem::path> ImportRequests{};
    std::vector<std::filesystem::path> OpenRequests{};
};

}

TEST_F(ContentBrowserPanelTest, DoubleClickingASceneAsksBeforeItIsOpened) {
    const auto scene{Assets.Write("Level.scene", "{}")};
    Start();
    DoubleClickTile(scene);
    EXPECT_THAT(OpenRequests, IsEmpty()) << "what was not saved would be lost";
    auto* const popup{ImGuiHarness::TopPopup()};
    ASSERT_NE(popup, nullptr);
    Gui.Activate(ImGuiPath{popup}.Str("Open"));
    Dispatcher.update();
    EXPECT_THAT(OpenRequests, ElementsAre(scene));
    EXPECT_EQ(ImGuiHarness::TopPopup(), nullptr);
}

TEST_F(ContentBrowserPanelTest, TheOpeningOfASceneCanBeCanceled) {
    const auto scene{Assets.Write("Level.scene", "{}")};
    Start();
    DoubleClickTile(scene);
    ASSERT_NE(ImGuiHarness::TopPopup(), nullptr);
    Gui.Activate(ImGuiPath{ImGuiHarness::TopPopup()}.Str("Cancel"));
    Gui.Frame(2);
    Dispatcher.update();
    EXPECT_THAT(OpenRequests, IsEmpty());
    EXPECT_EQ(ImGuiHarness::TopPopup(), nullptr);
}

TEST_F(ContentBrowserPanelTest, ShowsTheContentsOfTheAssetsFolder) {
    const auto folder{Assets.MakeDirectory("Models")};
    const auto file{Assets.Write("readme.txt", "text")};
    Start();
    EXPECT_TRUE(HoverTile(folder));
    EXPECT_TRUE(HoverTile(file));
}

TEST_F(ContentBrowserPanelTest, AnEmptyFolderCanBeDrawn) {
    Start();
    EXPECT_NE(Contents(), nullptr);
}

TEST_F(ContentBrowserPanelTest, AMissingAssetsFolderCanBeDrawn) {
    ContentBrowserPanel panel{Assets.Path() / "missing"};
    Show(panel);
    EXPECT_NE(ImGuiHarness::FindWindow("Content Browser"), nullptr);
    Gui.SetUI({});
}

TEST_F(ContentBrowserPanelTest, DoubleClickingAModelRequestsItsImport) {
    const auto model{Assets.Write("cube.obj", "")};
    Start();
    DoubleClickTile(model);
    EXPECT_THAT(ImportRequests, ElementsAre(model));
}

TEST_F(ContentBrowserPanelTest, TheImportRequestIsQueued) {
    const auto model{Assets.Write("cube.obj", "")};
    Start();
    ASSERT_TRUE(HoverTile(model));
    Gui.DoubleClick();
    EXPECT_THAT(ImportRequests, IsEmpty()) << "entities must not be created while the panels iterate the registry";
    Dispatcher.update<EditorEvents::ImportModelRequestedEvent>();
    EXPECT_THAT(ImportRequests, ElementsAre(model));
}

class ContentBrowserModelFormats : public ContentBrowserPanelTest, public testing::WithParamInterface<const char*> {};

TEST_P(ContentBrowserModelFormats, CanBeImported) {
    const auto model{Assets.Write(std::string{"model"} + GetParam(), "")};
    Start();
    DoubleClickTile(model);
    EXPECT_THAT(ImportRequests, ElementsAre(model));
}

INSTANTIATE_TEST_SUITE_P(Extensions, ContentBrowserModelFormats,
                         testing::Values(".obj", ".fbx", ".gltf", ".glb", ".dae", ".3ds", ".blend", ".ply", ".stl", ".FBX", ".Glb"),
                         [](const auto& info) { return std::string{info.param + 1} + "_" + std::to_string(info.index); });

class ContentBrowserOtherFormats : public ContentBrowserPanelTest, public testing::WithParamInterface<const char*> {};

TEST_P(ContentBrowserOtherFormats, CannotBeImported) {
    const auto file{Assets.Write(GetParam(), "")};
    Start();
    DoubleClickTile(file);
    EXPECT_THAT(ImportRequests, IsEmpty());
}

INSTANTIATE_TEST_SUITE_P(Files, ContentBrowserOtherFormats,
                         testing::Values("image.png", "notes.txt", "noextension", "model.obj.bak", ".obj"),
                         [](const auto& info) { return "File" + std::to_string(info.index); });

TEST_F(ContentBrowserPanelTest, AFolderNamedLikeAModelIsOpenedInstead) {
    const auto folder{Assets.MakeDirectory("pack.obj")};
    const auto inside{Assets.Write("pack.obj/cube.fbx", "")};
    Start();
    DoubleClickTile(folder);
    EXPECT_THAT(ImportRequests, IsEmpty());
    EXPECT_TRUE(HoverTile(inside));
}

TEST_F(ContentBrowserPanelTest, DoubleClickingAFolderOpensIt) {
    const auto folder{Assets.MakeDirectory("Models")};
    const auto model{Assets.Write("Models/cube.obj", "")};
    Start();
    EXPECT_FALSE(HoverTile(model));
    DoubleClickTile(folder);
    EXPECT_TRUE(HoverTile(model));
    EXPECT_FALSE(HoverTile(folder));
}

TEST_F(ContentBrowserPanelTest, TheUpButtonGoesBackToTheParent) {
    const auto folder{Assets.MakeDirectory("Models")};
    Start();
    DoubleClickTile(folder);
    Gui.Activate(NavigationBar().Str("##Up"));
    EXPECT_TRUE(HoverTile(folder));
}

TEST_F(ContentBrowserPanelTest, TheUpButtonCannotLeaveTheAssetsFolder) {
    const auto folder{Assets.MakeDirectory("Models")};
    Start();
    Gui.Activate(NavigationBar().Str("##Up"));
    EXPECT_TRUE(HoverTile(folder));
}

TEST_F(ContentBrowserPanelTest, TheBreadcrumbJumpsToAnAncestor) {
    const auto outer{Assets.MakeDirectory("Outer")};
    const auto inner{Assets.MakeDirectory("Outer/Inner")};
    const auto file{Assets.Write("Outer/Inner/file.txt", "")};
    Start();
    DoubleClickTile(outer);
    DoubleClickTile(inner);
    ASSERT_TRUE(HoverTile(file));

    Gui.Activate(NavigationBar().Int(1).Str("Outer"));
    EXPECT_TRUE(HoverTile(inner));
    Gui.Activate(NavigationBar().Int(0).Str("Assets"));
    EXPECT_TRUE(HoverTile(outer));
}

TEST_F(ContentBrowserPanelTest, ClickingAFolderInTheTreeOpensIt) {
    const auto folder{Assets.MakeDirectory("Models")};
    const auto model{Assets.Write("Models/cube.obj", "")};
    Start();
    auto* const tree{ImGuiHarness::FindWindowContaining("##FolderTree")};
    ASSERT_TRUE(Gui.Hover(ImGuiPath{tree}.Str(Paths::ToUtf8(Assets.Path()).c_str()).Str(Paths::ToUtf8(folder).c_str()), tree));
    Gui.Click();
    EXPECT_TRUE(HoverTile(model));
}

TEST_F(ContentBrowserPanelTest, SearchFiltersTheEntries) {
    const auto cube{Assets.Write("Cube.obj", "")};
    const auto sphere{Assets.Write("Sphere.obj", "")};
    Start();
    Gui.EnterText(NavigationBar().Str("ContentSearch").Str("##search"), "cub");
    EXPECT_TRUE(HoverTile(cube));
    EXPECT_FALSE(HoverTile(sphere));
}

TEST_F(ContentBrowserPanelTest, RefreshShowsNewFiles) {
    Start();
    const auto file{Assets.Write("new.txt", "")};
    Gui.Activate(NavigationBar().Str("Refresh"));
    EXPECT_TRUE(HoverTile(file));
}

TEST_F(ContentBrowserPanelTest, FoldersComeFirstAndEntriesAreSorted) {
    const auto b{Assets.Write("b.txt", "")};
    const auto a{Assets.Write("A.txt", "")};
    const auto folder{Assets.MakeDirectory("z")};
    Start();

    const auto tileX{[&](const std::filesystem::path& path) {
        EXPECT_TRUE(HoverTile(path));
        return ImGui::GetMousePos().x;
    }};
    const float folderX{tileX(folder)};
    const float aX{tileX(a)};
    const float bX{tileX(b)};
    EXPECT_LT(folderX, aX);
    EXPECT_LT(aX, bX);
}

TEST_F(ContentBrowserPanelTest, ReturnsToAssetsWhenTheCurrentFolderIsDeleted) {
    const auto folder{Assets.MakeDirectory("Models")};
    const auto file{Assets.Write("file.txt", "")};
    Start();
    DoubleClickTile(folder);
    std::filesystem::remove_all(folder);
    Gui.Frame(3);
    EXPECT_TRUE(HoverTile(file));
}

TEST_F(ContentBrowserPanelTest, TheContextMenuAddsAModelToTheScene) {
    const auto model{Assets.Write("cube.obj", "")};
    Start();
    ASSERT_TRUE(HoverTile(model));
    Gui.Click(ImGuiMouseButton_Right);
    Gui.ChooseMenuItem("Add to scene");
    Dispatcher.update();
    EXPECT_THAT(ImportRequests, ElementsAre(model));
}

TEST_F(ContentBrowserPanelTest, TheContextMenuCopiesThePath) {
    const auto file{Assets.Write("notes.txt", "")};
    Start();
    ASSERT_TRUE(HoverTile(file));
    Gui.Click(ImGuiMouseButton_Right);
    Gui.ChooseMenuItem("Copy path");
    EXPECT_EQ(Paths::FromUtf8(Gui.Clipboard()), file);
    EXPECT_THAT(Gui.Clipboard(), testing::Not(HasSubstr("\\")));
}

class ContentBrowserUnicode : public ContentBrowserPanelTest, public testing::WithParamInterface<const char8_t*> {};

TEST_P(ContentBrowserUnicode, FilesAndFoldersCanBeUsed) {
    const std::filesystem::path name{GetParam()};
    const auto folder{Assets.MakeDirectory(name)};
    const auto model{Assets.Write(name / (name.native() + std::filesystem::path{".obj"}.native()), "")};
    Start();
    DoubleClickTile(folder);
    DoubleClickTile(model);
    EXPECT_THAT(ImportRequests, ElementsAre(model));
    ASSERT_TRUE(HoverTile(model));
    Gui.Click(ImGuiMouseButton_Right);
    Gui.ChooseMenuItem("Copy path");
    EXPECT_EQ(Paths::FromUtf8(Gui.Clipboard()), model);
}

INSTANTIATE_TEST_SUITE_P(Names, ContentBrowserUnicode,
                         testing::Values(u8"citt\u00E0", u8"\u30E2\u30C7\u30EB", u8"\U0001F600"),
                         [](const auto& info) { return "Name" + std::to_string(info.index); });

#if defined(_WIN32)
TEST_F(ContentBrowserPanelTest, NamesThatAreNotValidUnicodeAreShown) {
    Assets.Write(std::filesystem::path{L"broken\xD800.obj"}, "");
    EXPECT_NO_THROW(Start());
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Toolbar
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class ToolbarPanelTest : public PanelTest {
protected:
    void SetUp() override {
        Gui.SetUI([this] {
            ImGui::SetNextWindowPos(ImVec2{0.f, 0.f});
            ImGui::SetNextWindowSize(ImVec2{1000.f, 100.f});
            ImGui::Begin("Toolbar");
            Toolbar.Draw(Dispatcher, Registry);
            ImGui::End();
        });
        Gui.Frame(2);
    }

    void Click(const char* const id) { Gui.Activate(ImGuiPath{ImGuiHarness::FindWindow("Toolbar")}.Str(id)); }

    EditorState State{};
    ToolbarPanel Toolbar{State};
    SimulationSettings& Simulation{Registry.ctx().emplace<SimulationSettings>(SimulationSettings{.IsPaused = true})};
};

}

TEST_F(ToolbarPanelTest, StartsWithTheWorldSpaceTranslationGizmo) {
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::TRANSLATE);
    EXPECT_EQ(State.GizmoMode, ImGuizmo::WORLD);
}

TEST_F(ToolbarPanelTest, ChoosesTheGizmo) {
    Click("##Rotate");
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::ROTATE);
    Click("##Scale");
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::SCALEU);
    Click("##Translate");
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::TRANSLATE);
}

TEST_F(ToolbarPanelTest, TogglesTheGizmoSpace) {
    Click("##Space");
    EXPECT_EQ(State.GizmoMode, ImGuizmo::LOCAL);
    Click("##Space");
    EXPECT_EQ(State.GizmoMode, ImGuizmo::WORLD);
}

TEST_F(ToolbarPanelTest, RunsAndPausesTheSimulation) {
    Click("##Play");
    EXPECT_FALSE(Simulation.IsPaused);
    Click("##Pause");
    EXPECT_TRUE(Simulation.IsPaused);
}

TEST_F(ToolbarPanelTest, StepsOnlyWhilePaused) {
    Click("##Step");
    Click("##Step");
    EXPECT_EQ(Simulation.PendingSteps, 2u);
    Click("##Play");
    Simulation.PendingSteps = 0;
    Click("##Step");
    EXPECT_EQ(Simulation.PendingSteps, 0u) << "disabled while running";
}

TEST_F(ToolbarPanelTest, StopsOnlyWhenThereIsASceneToGoBackTo) {
    int stops{0};
    constexpr auto count{[](int& counter, EditorEvents::StopRequestedEvent) { ++counter; }};
    Dispatcher.sink<EditorEvents::StopRequestedEvent>().connect<+count>(stops);
    auto& sceneBeforePlay{Registry.ctx().emplace<SceneBeforePlay>()};
    Click("##Stop");
    Dispatcher.update();
    EXPECT_EQ(stops, 0) << "disabled while the scene is edited";
    sceneBeforePlay.Copy = "The scene";
    Click("##Stop");
    EXPECT_EQ(stops, 0) << "not in the middle of the panels";
    Dispatcher.update();
    EXPECT_EQ(stops, 1);
}

TEST_F(ToolbarPanelTest, HasAPositiveHeight) {
    EXPECT_GT(ToolbarPanel::GetHeight(), 0.f);
}
