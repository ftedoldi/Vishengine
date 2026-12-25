// The editor panels that display framebuffers, and the whole editor.

#include "AssetStores/Handle.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Editor/EditorState.h"
#include "Editor/EditorViewports.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"
#include "Support/ImGuiHarness.h"
#include "Support/LogTesting.h"
#include "Support/SceneTesting.h"
#include "Support/TempDirectory.h"

#include "Components/Camera/GameCameraTag.h"
#include "Components/DeadTag.h"
#include "Components/Name.h"
#include "Components/RenderingComponents.h"
#include "Rendering/FramebufferStore.h"
#include "Core/Log.h"
#include "Core/Reflection/Registration.h"
#include "Editor/Panels/ContentBrowserPanel.h"
#include "Editor/Panels/Debug/CullingPanel.h"
#include "Editor/EditorLayer.h"
#include "Editor/EditorSelection.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/Panels/ScenePanel.h"
#include "Editor/ImGuiVulkanBackend.h"
#include "Editor/ImageTextures.h"
#include "Editor/Resources/OpenScene.h"
#include "Editor/Resources/SceneBeforePlay.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Editor/EditorEvents.h"
#include "Events/ApplicationEvents.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Paths.h"
#include "Debug/Components/DebugView.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Rendering/RenderFormats.h"
#include "Platform/Gpu/VulkanTypes.h"
#include "Resources/CullingSettings.h"
#include "Resources/SimulationSettings.h"
#include "Resources/ViewportSizes.h"
#include "Systems/DestroyDeadSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {

class EditorTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        for (const auto id : {MainView, DebugOutput}) {
            FramebufferSpec spec{.Width = 64, .Height = 64};
            spec.ColorFormats.push_back(GpuFormat::RGBA8);
            EXPECT_EQ(Framebuffers.Add(std::make_unique<Framebuffer>(Device(), spec)), id);
        }
        EditorTheme::LoadFonts();
        EditorTheme::Apply(1.f);
        // The panels show the framebuffers as the backend of ImGui does: nothing is drawn here, but its textures are made.
        ImGuiVulkanBackend::Init(Device(), ColorFormat);
        Textures = std::make_unique<ImageTextures>(Device());

        Dispatcher.sink<ApplicationEvents::ExitRequestedEvent>().connect<&EditorTest::OnExitRequested>(this);
        Dispatcher.sink<EditorEvents::ImportModelRequestedEvent>().connect<&EditorTest::OnImportRequested>(this);
        Dispatcher.sink<EditorEvents::SaveSceneRequestedEvent>().connect<&EditorTest::OnSaveRequested>(this);
    }

    void TearDown() override {
        if (Textures) {
            // Before the backend that owns their descriptors.
            Textures->Release();
            ImGuiVulkanBackend::Shutdown();
        }
        GpuTest::TearDown();
    }

    void OnExitRequested(const ApplicationEvents::ExitRequestedEvent&) { ++ExitRequests; }
    void OnImportRequested(const EditorEvents::ImportModelRequestedEvent& event) { ImportRequests.push_back(event.ModelPath); }
    void OnSaveRequested(const EditorEvents::SaveSceneRequestedEvent& event) { SaveRequests.push_back(event.ScenePath); }

    glm::ivec2 ViewportSize(const Handle<Framebuffer> framebuffer) { return Registry.ctx().emplace<ViewportSizes>().Sizes[framebuffer]; }

    const ScenePanelInputState& PanelState() { return Registry.ctx().emplace<ScenePanelInputState>(); }

    // Presses the mouse button on the content browser tile of a file and moves to position, without releasing.
    void DragTileTo(const std::filesystem::path& path, const ImVec2 position) {
        auto* const contents{ImGuiHarness::FindWindowContaining("##Contents")};
        ASSERT_TRUE(Gui.Hover(ImGuiPath{contents}.Str(Paths::ToUtf8(path).c_str()).Str("##Tile"), contents));
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        Gui.Frame(2);
        const auto start{ImGui::GetMousePos()};
        Gui.MoveMouse(ImVec2{start.x + 15.f, start.y + 15.f});
        Gui.MoveMouse(position);
    }

    void ReleaseMouse() {
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        Gui.Frame(3);
    }

    // In the order they are added.
    static constexpr Handle<Framebuffer> MainView{0, 1};
    static constexpr Handle<Framebuffer> DebugOutput{1, 1};

    ImGuiHarness Gui{};
    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
    FramebufferStore Framebuffers{};
    std::unique_ptr<ImageTextures> Textures{};
    // What the backend of ImGui keeps a pointer to.
    VkFormat ColorFormat{VE::Vulkan::ToVulkan(VE::RenderFormats::Color)};

    std::vector<std::filesystem::path> ImportRequests{};
    std::vector<std::filesystem::path> SaveRequests{};
    int ExitRequests{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// Image textures
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr GpuImageSpec ShownImageSpec{.Width = 4, .Height = 4, .Usage = GpuImageUsage::Sampled | GpuImageUsage::ColorAttachment};

}

TEST_F(EditorTest, AnImageMadeAgainGetsATextureOfItsOwn) {
    GpuImage image{Device(), ShownImageSpec};
    const auto first{Textures->Get(image)};
    EXPECT_EQ(Textures->Get(image), first) << "kept while the image is the same";
    // As a framebuffer that is resized: another image at the same address.
    image = GpuImage{Device(), ShownImageSpec};
    EXPECT_NE(Textures->Get(image), first);
}

TEST_F(EditorTest, TheTextureOfAnImageThatIsNotShownIsRemoved) {
    const GpuImage image{Device(), ShownImageSpec};
    const auto first{Textures->Get(image)};
    // The next frame begins, and shows it again.
    Textures->RemoveUnused();
    EXPECT_EQ(Textures->Get(image), first);
    // A frame that does not: when the next one begins, the texture goes.
    Textures->RemoveUnused();
    Textures->RemoveUnused();
    EXPECT_NE(Textures->Get(image), first);
}

// ---------------------------------------------------------------------------------------------------------------------
// Scene panel
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class ScenePanelTest : public EditorTest {
protected:
    void SetUp() override {
        EditorTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Panel = std::make_unique<ScenePanel>(&Framebuffers, Textures.get(), MainView, State);
        CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
        Gui.SetUI([this] {
            ImGui::SetNextWindowPos(WindowPosition);
            ImGui::SetNextWindowSize(WindowSize);
            Panel->OnRender(Dispatcher, Registry);
        });
        UpdateTransforms();
        Gui.Frame(3);
    }

    void UpdateTransforms() { TransformSystem{}.Update(Registry); }

    entt::entity MakeSelected(const glm::vec3 position, const entt::entity parent = entt::null) {
        const auto entity{SceneTesting::MakeNode(Registry, Transform{position}, parent)};
        UpdateTransforms();
        EditorSelection::Select(Registry, entity);
        return entity;
    }

    static ImVec2 ViewportCenter() {
        const auto rect{ImGuiHarness::FindWindow("Scene")->InnerRect};
        return rect.GetCenter();
    }

    void HoverViewport() {
        // Away from the center, where the gizmo is.
        Gui.MoveMouse(ImVec2{WindowPosition.x + 40.f, WindowPosition.y + WindowSize.y - 40.f});
    }

    bool IsHovered() { return Registry.ctx().get<ScenePanelInputState>().IsHovered; }

    void Drag(const ImVec2 from, const ImVec2 to) {
        Gui.MoveMouse(from);
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        Gui.Frame(2);
        for (int i{1}; i <= 5; ++i) {
            const float t{static_cast<float>(i) / 5.f};
            Gui.MoveMouse(ImVec2{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t});
            // The gizmo starts every frame from the current world transform.
            UpdateTransforms();
        }
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        Gui.Frame(2);
    }

    // Distance in pixels, from the center of the gizmo, of a point along its arrows (they are 25 pixels long).
    static constexpr float GizmoArrow{18.f};

    ImVec2 WindowPosition{100.f, 50.f};
    ImVec2 WindowSize{500.f, 500.f};
    EditorState State{};
    std::unique_ptr<ScenePanel> Panel{};
    entt::entity CameraEntity{};
};

}

TEST_F(ScenePanelTest, AnnouncesItsPositionAndSize) {
    EXPECT_EQ(ViewportSize(MainView).x, 500);
    // The title bar is not part of the viewport.
    EXPECT_GT(ViewportSize(MainView).y, 440);
    EXPECT_LT(ViewportSize(MainView).y, 500);
    EXPECT_EQ(PanelState().Size, glm::vec2(ViewportSize(MainView)));
    EXPECT_FLOAT_EQ(PanelState().Position.x, 100.f);
    EXPECT_FLOAT_EQ(PanelState().Position.y, 50.f + 500.f - PanelState().Size.y);
}

TEST_F(ScenePanelTest, AnnouncesSizeChanges) {
    WindowSize.x = 300.f;
    Gui.Frame(2);
    EXPECT_EQ(ViewportSize(MainView).x, 300);
    EXPECT_FLOAT_EQ(PanelState().Size.x, 300.f);
    EXPECT_FLOAT_EQ(PanelState().Position.x, 100.f) << "it did not move";
}

TEST_F(ScenePanelTest, AnnouncesPositionChanges) {
    const auto size{PanelState().Size};
    WindowPosition = ImVec2{10.f, 20.f};
    Gui.Frame(2);
    EXPECT_FLOAT_EQ(PanelState().Position.x, 10.f);
    EXPECT_EQ(PanelState().Size, size) << "the size did not change";
}

TEST_F(ScenePanelTest, TheFramebufferHasTheSizeInPhysicalPixels) {
    ImGui::GetIO().DisplayFramebufferScale = ImVec2{2.f, 2.f};
    Gui.Frame(2);
    EXPECT_EQ(ViewportSize(MainView).x, 1000);
    EXPECT_FLOAT_EQ(PanelState().Size.x, 500.f) << "the mouse position is still in window coordinates";
}

TEST_F(ScenePanelTest, KnowsWhenTheGizmoIsUnderTheCursor) {
    MakeSelected({0.f, 0.f, -10.f});
    Gui.Frame(3);
    const auto center{ViewportCenter()};
    Gui.MoveMouse(ImVec2{center.x + GizmoArrow, center.y});
    EXPECT_TRUE(PanelState().IsGizmoActive);
    HoverViewport();
    EXPECT_FALSE(PanelState().IsGizmoActive);
    Gui.MoveMouse(ImVec2{center.x + GizmoArrow, center.y});
    EditorSelection::Clear(Registry);
    Gui.Frame();
    EXPECT_FALSE(PanelState().IsGizmoActive) << "there is no gizmo without a selection";
}

TEST_F(ScenePanelTest, WhatIsBehindTheCameraHasNoGizmo) {
    MakeSelected({0.f, 0.f, 10.f});
    Gui.Frame(3);
    const auto center{ViewportCenter()};
    for (const float arrow : {GizmoArrow, -GizmoArrow}) {
        Gui.MoveMouse(ImVec2{center.x + arrow, center.y});
        EXPECT_FALSE(PanelState().IsGizmoActive) << arrow;
        Gui.MoveMouse(ImVec2{center.x, center.y + arrow});
        EXPECT_FALSE(PanelState().IsGizmoActive) << arrow;
    }
}

TEST_F(ScenePanelTest, WhatIsAsFarAsTheCameraSeesHasAGizmo) {
    MakeSelected({0.f, 0.f, -99.5f});
    Gui.Frame(3);
    const auto center{ViewportCenter()};
    Gui.MoveMouse(ImVec2{center.x + GizmoArrow, center.y});
    EXPECT_TRUE(PanelState().IsGizmoActive);
}

TEST_F(ScenePanelTest, KnowsWhenItIsHovered) {
    HoverViewport();
    EXPECT_TRUE(IsHovered());
    Gui.MoveMouse(ImVec2{1000.f, 600.f});
    EXPECT_FALSE(IsHovered());
}

TEST_F(ScenePanelTest, KeyboardShortcutsChooseTheGizmo) {
    HoverViewport();
    Gui.PressKey(ImGuiKey_E);
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::ROTATE);
    Gui.PressKey(ImGuiKey_R);
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::SCALE);
    Gui.PressKey(ImGuiKey_W);
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::TRANSLATE);
    Gui.PressKey(ImGuiKey_T);
    EXPECT_EQ(State.GizmoMode, ImGuizmo::LOCAL);
    Gui.PressKey(ImGuiKey_T);
    EXPECT_EQ(State.GizmoMode, ImGuizmo::WORLD);
}

TEST_F(ScenePanelTest, EscapeClearsTheSelection) {
    MakeSelected({0.f, 0.f, -10.f});
    HoverViewport();
    Gui.PressKey(ImGuiKey_Escape);
    EXPECT_TRUE(EditorSelection::GetSelected(Registry) == entt::null);
}

TEST_F(ScenePanelTest, DeleteMarksTheSelectionAsDead) {
    const auto parent{MakeSelected({0.f, 0.f, -10.f})};
    const auto child{SceneTesting::MakeNode(Registry, Transform{}, parent)};
    HoverViewport();
    Gui.PressKey(ImGuiKey_Delete);
    EXPECT_TRUE(Registry.all_of<DeadTag>(parent));
    EXPECT_TRUE(Registry.valid(child)) << "nothing is destroyed while the panels are drawn";
    EXPECT_FALSE(Registry.all_of<DeadTag>(CameraEntity));
}

TEST_F(ScenePanelTest, DeleteWithoutSelectionDoesNothing) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    HoverViewport();
    Gui.PressKey(ImGuiKey_Delete);
    EXPECT_TRUE(Registry.view<DeadTag>().empty());
    EXPECT_TRUE(Registry.valid(entity));
}

TEST_F(ScenePanelTest, ShortcutsAreDisabledWhileFlying) {
    const auto entity{MakeSelected({0.f, 0.f, -10.f})};
    HoverViewport();
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, true);
    Gui.Frame();
    Gui.PressKey(ImGuiKey_E);
    Gui.PressKey(ImGuiKey_Delete);
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::TRANSLATE);
    EXPECT_FALSE(Registry.all_of<DeadTag>(entity));
}

TEST_F(ScenePanelTest, ShortcutsNeedTheViewport) {
    Gui.SetUI([this] {
        ImGui::SetNextWindowPos(WindowPosition);
        ImGui::SetNextWindowSize(WindowSize);
        Panel->OnRender(Dispatcher, Registry);
        ImGui::SetNextWindowPos(ImVec2{700.f, 50.f});
        ImGui::SetNextWindowSize(ImVec2{200.f, 200.f});
        ImGui::Begin("Other");
        ImGui::End();
    });
    Gui.Frame(2);
    Gui.MoveMouse(ImVec2{800.f, 150.f});
    Gui.Click();
    Gui.PressKey(ImGuiKey_E);
    EXPECT_EQ(State.GizmoOperation, ImGuizmo::TRANSLATE);
}

TEST_F(ScenePanelTest, TheGizmoMovesTheSelection) {
    const auto entity{MakeSelected({0.f, 0.f, -10.f})};
    Gui.Frame(3);
    const auto center{ViewportCenter()};
    // Grab the X arrow, which points to the right.
    Drag(ImVec2{center.x + GizmoArrow, center.y}, ImVec2{center.x + GizmoArrow + 100.f, center.y});
    const auto& position{Registry.get<RelativeTransform>(entity).Value.Position};
    // 500 pixels are 20 units at distance 10.
    EXPECT_NEAR(position.x, 4.f, 0.5f);
    EXPECT_NEAR(position.y, 0.f, 1e-3f);
    EXPECT_NEAR(position.z, -10.f, 1e-3f);
}

TEST_F(ScenePanelTest, TheGizmoSnapsWhileCtrlIsHeld) {
    const auto entity{MakeSelected({0.f, 0.f, -10.f})};
    State.TranslationSnap = 3.f;
    Gui.Frame(3);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    const auto center{ViewportCenter()};
    Drag(ImVec2{center.x + GizmoArrow, center.y}, ImVec2{center.x + GizmoArrow + 100.f, center.y});
    EXPECT_NEAR(Registry.get<RelativeTransform>(entity).Value.Position.x, 3.f, 1e-3f);
}

TEST_F(ScenePanelTest, TheGizmoScalesAlongAnAxisOrAlongAll) {
    // Not on the axes of the camera, where the gizmo cannot tell which handle the mouse is on. A unit is 25 pixels there.
    const auto entity{MakeSelected({2.f, -3.f, -10.f})};
    State.GizmoOperation = ImGuizmo::SCALE;
    Gui.Frame(3);
    const ImVec2 middle{ViewportCenter().x + 50.f, ViewportCenter().y + 75.f};
    Drag(ImVec2{middle.x + GizmoArrow, middle.y}, ImVec2{middle.x + GizmoArrow + 30.f, middle.y});
    const auto alongX{Registry.get<RelativeTransform>(entity).Value.Scale};
    EXPECT_GT(alongX.x, 1.2f);
    EXPECT_NEAR(alongX.y, 1.f, 1e-3f);
    EXPECT_NEAR(alongX.z, 1.f, 1e-3f);

    // Its middle keeps the proportions.
    UpdateTransforms();
    Gui.Frame(3);
    Drag(middle, ImVec2{middle.x + 60.f, middle.y});
    const auto scaled{Registry.get<RelativeTransform>(entity).Value.Scale};
    EXPECT_GT(scaled.y, 1.1f);
    EXPECT_NEAR(scaled.x / scaled.y, alongX.x / alongX.y, 1e-2f);
    EXPECT_NEAR(scaled.z, scaled.y, 1e-3f);
}

TEST_F(ScenePanelTest, TheGizmoTakesTheParentIntoAccount) {
    const auto parent{SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, -10.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f}), 2.f})};
    const auto child{MakeSelected({0.f, 0.f, 0.f}, parent)};
    Gui.Frame(3);
    const auto center{ViewportCenter()};
    Drag(ImVec2{center.x + GizmoArrow, center.y}, ImVec2{center.x + GizmoArrow + 100.f, center.y});
    UpdateTransforms();
    EXPECT_NEAR(Registry.get<WorldTransform>(child).Value.Position.x, 4.f, 0.5f);
    EXPECT_NEAR(Registry.get<WorldTransform>(child).Value.Position.z, -10.f, 1e-2f);
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(child).Value.Scale, glm::vec3(1.f), 1e-3f);
    EXPECT_VEC3_NEAR(Registry.get<WorldTransform>(parent).Value.Position, glm::vec3(0.f, 0.f, -10.f), 1e-5f);
}

TEST_F(ScenePanelTest, AnUntouchedGizmoChangesNothing) {
    const auto entity{MakeSelected({1.f, 2.f, -10.f})};
    HoverViewport();
    Gui.Frame(5);
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(entity).Value.Position, glm::vec3(1.f, 2.f, -10.f), 0.f);
    EXPECT_FALSE(Registry.all_of<TransformDirtyFlag>(entity));
}

TEST_F(ScenePanelTest, EntitiesWithoutATransformHaveNoGizmo) {
    const auto entity{Registry.create()};
    EditorSelection::Select(Registry, entity);
    EXPECT_NO_FATAL_FAILURE(Gui.Frame(3));
    EXPECT_FALSE(PanelState().IsGizmoActive);
}

TEST_F(ScenePanelTest, WorksWithoutAnEditorCamera) {
    MakeSelected({0.f, 0.f, -10.f});
    Registry.destroy(CameraEntity);
    EXPECT_NO_FATAL_FAILURE(Gui.Frame(3));
}

// ---------------------------------------------------------------------------------------------------------------------
// Drag and drop of models from the content browser to the scene
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class ModelDragDropTest : public EditorTest {
protected:
    // The scene on the left, the content browser on the right and an empty area at the bottom.
    void Start() {
        SceneTesting::MakeActiveEditorCamera(Registry);
        TransformSystem{}.Update(Registry);
        Browser = std::make_unique<ContentBrowserPanel>(Assets.Path());
        Scene = std::make_unique<ScenePanel>(&Framebuffers, Textures.get(), MainView, State);
        Gui.SetUI([this] {
            ImGui::SetNextWindowPos(ImVec2{0.f, 0.f});
            ImGui::SetNextWindowSize(ImVec2{400.f, 400.f});
            Scene->OnRender(Dispatcher, Registry);
            ImGui::SetNextWindowPos(ImVec2{420.f, 0.f});
            ImGui::SetNextWindowSize(ImVec2{800.f, 400.f});
            Browser->OnRender(Dispatcher, Registry);
        });
        Gui.Frame(3);
    }

    static constexpr ImVec2 InScene{200.f, 210.f};
    static constexpr ImVec2 Outside{600.f, 600.f};

    TempDirectory Assets{};
    EditorState State{};
    std::unique_ptr<ScenePanel> Scene{};
    std::unique_ptr<ContentBrowserPanel> Browser{};
};

class ModelDragDropFormats : public ModelDragDropTest, public testing::WithParamInterface<const char8_t*> {};

}

TEST_F(ModelDragDropTest, DroppingAModelInTheSceneRequestsItsImport) {
    const auto model{Assets.Write("cube.obj", "")};
    Start();
    DragTileTo(model, InScene);
    EXPECT_NE(ImGui::GetDragDropPayload(), nullptr);
    Dispatcher.update();
    EXPECT_THAT(ImportRequests, testing::IsEmpty()) << "only when it is released";

    ReleaseMouse();
    EXPECT_THAT(ImportRequests, testing::IsEmpty()) << "entities must not be created while the panels are drawn";
    Dispatcher.update<EditorEvents::ImportModelRequestedEvent>();
    EXPECT_THAT(ImportRequests, testing::ElementsAre(model));

    Gui.Frame(5);
    Dispatcher.update();
    EXPECT_EQ(ImportRequests.size(), 1u) << "only once";
}

TEST_P(ModelDragDropFormats, CanBeDropped) {
    const auto model{Assets.Write(std::filesystem::path{GetParam()}, "")};
    Start();
    DragTileTo(model, InScene);
    ReleaseMouse();
    Dispatcher.update();
    EXPECT_THAT(ImportRequests, testing::ElementsAre(model));
}

INSTANTIATE_TEST_SUITE_P(Files, ModelDragDropFormats,
                         testing::Values(u8"a.fbx", u8"a.gltf", u8"a.GLB", u8"a.dae", u8"citt\u00E0 \u30E2\u30C7\u30EB.obj"),
                         [](const auto& info) { return "File" + std::to_string(info.index); });

TEST_F(ModelDragDropTest, DroppingElsewhereDoesNothing) {
    const auto model{Assets.Write("cube.obj", "")};
    Start();
    DragTileTo(model, InScene);
    Gui.MoveMouse(Outside);
    ReleaseMouse();
    Dispatcher.update();
    EXPECT_THAT(ImportRequests, testing::IsEmpty());
    EXPECT_EQ(ImGui::GetDragDropPayload(), nullptr);
}

TEST_F(ModelDragDropTest, OtherFilesAndFoldersCannotBeDragged) {
    const auto image{Assets.Write("image.png", "")};
    const auto folder{Assets.MakeDirectory("folder.obj")};
    Start();
    for (const auto& path : {image, folder}) {
        DragTileTo(path, InScene);
        EXPECT_EQ(ImGui::GetDragDropPayload(), nullptr);
        ReleaseMouse();
        Dispatcher.update();
        EXPECT_THAT(ImportRequests, testing::IsEmpty());
    }
}

TEST_F(ModelDragDropTest, TheSelectionAndItsGizmoAreNotAffected) {
    const auto model{Assets.Write("cube.obj", "")};
    const auto entity{SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, -10.f}})};
    EditorSelection::Select(Registry, entity);
    Start();
    DragTileTo(model, InScene);
    Gui.MoveMouse(ImVec2{InScene.x + 60.f, InScene.y});
    ReleaseMouse();
    EXPECT_EQ(EditorSelection::GetSelected(Registry), entity);
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(entity).Value.Position, glm::vec3(0.f, 0.f, -10.f), 0.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Culling debug view
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CullingPanelTest : public EditorTest {
protected:
    void SetUp() override {
        EditorTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Panel = std::make_unique<CullingPanel>(&Framebuffers, Textures.get(), DebugOutput);
    }

    void Start() {
        Gui.SetUI([this] {
            if (Panel->IsVisible) {
                Panel->OnRender(Dispatcher, Registry);
            }
            Panel->Update(Registry);
            // The end of the frame.
            DestroyDeadSystem::Update(Registry);
        });
        Gui.Frame(3);
    }

    std::size_t DebugCameraCount() { return Registry.view<GameCameraTag>().size(); }

    std::unique_ptr<CullingPanel> Panel{};
};

}

TEST_F(CullingPanelTest, IsHiddenByDefaultAndCostsNothing) {
    EXPECT_FALSE(Panel->IsVisible);
    Start();
    EXPECT_EQ(DebugCameraCount(), 0u);
}

TEST_F(CullingPanelTest, CreatesOneDebugCameraWhenShown) {
    Panel->IsVisible = true;
    Start();
    Gui.Frame(5);
    ASSERT_EQ(DebugCameraCount(), 1u);
    const auto camera{Registry.view<GameCameraTag>().front()};
    const auto& view{Registry.get<View>(camera)};
    EXPECT_EQ(view.Output, DebugOutput);
    EXPECT_EQ(view.Viewpoint, camera);
    EXPECT_TRUE(Registry.get<DebugView>(camera).ShownCullingViewpoint == entt::null) << "there is no editor camera";
    EXPECT_TRUE(view.Layers.Contains(RenderLayer::SceneMeshes));
    EXPECT_TRUE(view.Layers.Contains(RenderLayer::Culling));
}

TEST_F(CullingPanelTest, ShowsWhatTheEditorCameraCulls) {
    const auto editorCamera{SceneTesting::MakeActiveEditorCamera(Registry)};
    Panel->IsVisible = true;
    Start();
    EXPECT_EQ(Registry.get<DebugView>(Registry.view<GameCameraTag>().front()).ShownCullingViewpoint, editorCamera);
}

TEST_F(CullingPanelTest, AnnouncesItsSize) {
    Panel->IsVisible = true;
    Start();
    EXPECT_FLOAT_EQ(static_cast<float>(ViewportSize(DebugOutput).x), ImGuiHarness::FindWindow("Culling Debug View")->Size.x);
    EXPECT_GT(ViewportSize(DebugOutput).y, 100);
}

TEST_F(CullingPanelTest, SwitchesTheSearchForWhatIsHidden) {
    Panel->IsVisible = true;
    Start();
    EXPECT_TRUE(Registry.ctx().get<const CullingSettings>().Occlusion);
    Gui.Activate(ImGuiPath{ImGuiHarness::FindWindow("Culling Debug View")}.Str("Leave out what is hidden"));
    EXPECT_FALSE(Registry.ctx().get<const CullingSettings>().Occlusion);
}

TEST_F(CullingPanelTest, DestroysTheDebugCameraWhenHidden) {
    Panel->IsVisible = true;
    Start();
    Panel->IsVisible = false;
    Gui.Frame();
    EXPECT_EQ(DebugCameraCount(), 0u);
    EXPECT_TRUE(Registry.view<View>().empty());

    Panel->IsVisible = true;
    Gui.Frame(2);
    EXPECT_EQ(DebugCameraCount(), 1u);
}

TEST_F(CullingPanelTest, RecreatesADeletedDebugCamera) {
    Panel->IsVisible = true;
    Start();
    Registry.destroy(Registry.view<GameCameraTag>().front());
    Gui.Frame(2);
    EXPECT_EQ(DebugCameraCount(), 1u);
}

// ---------------------------------------------------------------------------------------------------------------------
// The whole editor
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class EditorLayerTest : public EditorTest {
protected:
    void SetUp() override {
        EditorTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        SceneTesting::MakeActiveEditorCamera(Registry);
        Editor = std::make_unique<EditorLayer>(&Framebuffers, Textures.get(), EditorViewports{MainView, DebugOutput}, Assets.Path());
        Gui.SetUI([this] {
            Editor->OnRender(Dispatcher, Registry);
            // The end of the frame.
            DestroyDeadSystem::Update(Registry);
        });
        Gui.Frame(5);
    }

    static bool IsShown(const char* const window) { return ImGuiHarness::FindWindow(window) != nullptr; }

    TempDirectory Assets{};
    std::unique_ptr<EditorLayer> Editor{};
};

}

TEST_F(EditorLayerTest, ShowsTheDefaultPanels) {
    for (const auto* const panel : {"Hierarchy", "Scene", "Inspector", "Console", "Content Browser"}) {
        EXPECT_TRUE(IsShown(panel)) << panel;
    }
    for (const auto* const panel : {"Profiler", "Culling Debug View", "Controls"}) {
        EXPECT_FALSE(IsShown(panel)) << panel;
    }
}

TEST_F(EditorLayerTest, TheDefaultLayoutDocksThePanelsWithoutOverlaps) {
    std::vector<ImRect> rects{};
    for (const auto* const panel : {"Hierarchy", "Scene", "Inspector", "Console", "Content Browser"}) {
        const auto* const window{ImGuiHarness::FindWindow(panel)};
        ASSERT_NE(window, nullptr) << panel;
        EXPECT_TRUE(window->DockIsActive) << panel;
        EXPECT_GT(window->Size.x, 50.f) << panel;
        EXPECT_GT(window->Size.y, 50.f) << panel;
        auto rect{window->Rect()};
        rect.Expand(-2.f);
        for (const auto& other : rects) {
            EXPECT_FALSE(rect.Overlaps(other)) << panel;
        }
        rects.push_back(rect);
    }
}

class EditorViewMenu : public EditorLayerTest, public testing::WithParamInterface<const char*> {};

TEST_P(EditorViewMenu, HidesAndShowsThePanel) {
    Gui.ChooseMainMenuItem("View", GetParam());
    EXPECT_FALSE(IsShown(GetParam()));
    Gui.ChooseMainMenuItem("View", GetParam());
    EXPECT_TRUE(IsShown(GetParam()));
}

INSTANTIATE_TEST_SUITE_P(Panels, EditorViewMenu,
                         testing::Values("Hierarchy", "Scene", "Inspector", "Scene Settings", "Console", "Content Browser"),
                         [](const auto& info) {
                             std::string name{info.param};
                             std::erase(name, ' ');
                             return name;
                         });

TEST_F(EditorLayerTest, ResetLayoutShowsEveryPanelAgain) {
    Gui.ChooseMainMenuItem("View", "Hierarchy");
    Gui.ChooseMainMenuItem("View", "Console");
    Gui.ChooseMainMenuItem("View", "Reset Layout");
    Gui.Frame(3);
    EXPECT_TRUE(IsShown("Hierarchy"));
    EXPECT_TRUE(IsShown("Console"));
    EXPECT_TRUE(ImGuiHarness::FindWindow("Hierarchy")->DockIsActive);
}

TEST_F(EditorLayerTest, TheSettingsOfTheSceneAreBehindTheInspector) {
    const auto* const inspector{ImGuiHarness::FindWindow("Inspector")};
    const auto* const settings{ImGuiHarness::FindWindow("Scene Settings")};
    ASSERT_NE(settings, nullptr);
    EXPECT_EQ(settings->DockNode, inspector->DockNode);
    EXPECT_TRUE(inspector->DockTabIsVisible) << "what is selected is seen first";
    EXPECT_FALSE(settings->DockTabIsVisible);
}

TEST_F(EditorLayerTest, ExitIsRequestedFromTheFileMenu) {
    Gui.ChooseMainMenuItem("File", "Exit");
    Dispatcher.update();
    EXPECT_EQ(ExitRequests, 1);
}

TEST_F(EditorLayerTest, ASceneWithAFileIsSavedInIt) {
    Registry.ctx().emplace<OpenScene>().Path = "Level.scene";
    Gui.ChooseMainMenuItem("File", "Save Scene");
    Dispatcher.update();
    EXPECT_THAT(SaveRequests, testing::ElementsAre("Level.scene"));
    EXPECT_EQ(ImGuiHarness::TopPopup(), nullptr);
}

TEST_F(EditorLayerTest, ASceneWithoutAFileAsksForItsName) {
    Gui.ChooseMainMenuItem("File", "Save Scene");
    Gui.Frame(2);
    auto* const popup{ImGuiHarness::TopPopup()};
    ASSERT_NE(popup, nullptr);
    Gui.EnterText(ImGuiPath{popup}.Str("##Name"), "First level");
    Gui.Frame(2);
    if (ImGuiHarness::TopPopup()) {
        Gui.Activate(ImGuiPath{popup}.Str("Save"));
    }
    Dispatcher.update();
    EXPECT_THAT(SaveRequests, testing::ElementsAre(Assets.Path() / "Scenes" / "First level.scene"));
}

TEST_F(EditorLayerTest, ASceneIsNotSavedWithoutAName) {
    Gui.ChooseMainMenuItem("File", "Save Scene As...");
    Gui.Frame(2);
    ASSERT_NE(ImGuiHarness::TopPopup(), nullptr);
    Gui.Activate(ImGuiPath{ImGuiHarness::TopPopup()}.Str("Save"));
    Dispatcher.update();
    EXPECT_THAT(SaveRequests, testing::IsEmpty());
}

TEST_F(EditorLayerTest, TheKeyboardSavesTheScene) {
    Registry.ctx().emplace<OpenScene>().Path = "Level.scene";
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    Gui.PressKey(ImGuiKey_S);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false);
    Gui.Frame(2);
    Dispatcher.update();
    EXPECT_THAT(SaveRequests, testing::ElementsAre("Level.scene"));
}

// The game hears the keyboard while the viewport is hovered: see PlaySession.
TEST_F(EditorLayerTest, TheKeysOfAGameDoNotReachTheButtonsOfTheEditor) {
    auto& simulation{Registry.ctx().emplace<SimulationSettings>(SimulationSettings{.IsPaused = true})};
    const auto hasKeyboard{[this] { return Registry.ctx().get<const ScenePanelInputState>().HasKeyboard; }};
    const auto* const host{ImGuiHarness::FindWindow("##EditorHost")};
    ASSERT_TRUE(Gui.Hover(ImGuiPath{host}.Str("##Play"), host));
    Gui.Click();
    ASSERT_FALSE(simulation.IsPaused);

    Gui.MoveMouse(ImGuiHarness::FindWindow("Scene")->Rect().GetCenter());
    ASSERT_TRUE(hasKeyboard());
    for (const auto key : {ImGuiKey_RightArrow, ImGuiKey_RightArrow, ImGuiKey_LeftArrow, ImGuiKey_DownArrow}) {
        Gui.PressKey(key);
        EXPECT_TRUE(hasKeyboard()) << "after " << ImGui::GetKeyName(key);
    }
    Gui.PressKey(ImGuiKey_RightArrow);
    Gui.PressKey(ImGuiKey_Space);
    Gui.Frame(2);
    EXPECT_FALSE(simulation.IsPaused) << "the button beside Play was pressed";

    Gui.MoveMouse(ImGuiHarness::FindWindow("Hierarchy")->Rect().GetCenter());
    EXPECT_FALSE(hasKeyboard());
    EXPECT_TRUE(ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) << "out of the viewport the keyboard moves in the panels, as before";
}

TEST_F(EditorLayerTest, TheViewportIsNotHoveredWhileATextIsWritten) {
    const auto entity{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(entity, "Old name");
    EditorSelection::Select(Registry, entity);
    Gui.Frame(2);
    const auto* const inspector{ImGuiHarness::FindWindow("Inspector")};
    ASSERT_TRUE(Gui.Hover(ImGuiPath{inspector}.Int(static_cast<int>(entt::to_integral(entity))).Str("##Name"), inspector));
    Gui.Click();
    ASSERT_TRUE(ImGui::GetIO().WantTextInput);
    Gui.MoveMouse(ImGuiHarness::FindWindow("Scene")->Rect().GetCenter());
    EXPECT_FALSE(Registry.ctx().get<const ScenePanelInputState>().HasKeyboard) << "the letters are of the name, not of the game";
    EXPECT_TRUE(Registry.ctx().get<const ScenePanelInputState>().IsHovered);
}

TEST_F(EditorLayerTest, ASceneIsNotSavedWhileItIsPlayed) {
    Registry.ctx().emplace<OpenScene>().Path = "Level.scene";
    Registry.ctx().emplace<SceneBeforePlay>().Copy = "The scene";
    Log::Clear();
    Gui.ChooseMainMenuItem("File", "Save Scene");
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    Gui.PressKey(ImGuiKey_S);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false);
    Gui.Frame(2);
    Dispatcher.update();
    EXPECT_THAT(SaveRequests, testing::IsEmpty()) << "the file would have what the game did";
    EXPECT_EQ(LogTesting::Messages(LogLevel::Warning).size(), 1u) << "who presses the keys must know it";
    Log::Clear();
}

TEST_F(EditorLayerTest, TheProfilerIsShownFromTheDebugMenu) {
    Gui.ChooseMainMenuItem("Debug", "Profiler");
    EXPECT_TRUE(IsShown("Profiler"));
}

TEST_F(EditorLayerTest, TheCullingViewIsShownFromTheDebugMenu) {
    Gui.ChooseMainMenuItem("Debug", "Culling Debug View");
    EXPECT_TRUE(IsShown("Culling Debug View"));
    EXPECT_EQ(Registry.view<GameCameraTag>().size(), 1u);
    Gui.ChooseMainMenuItem("Debug", "Culling Debug View");
    EXPECT_EQ(Registry.view<GameCameraTag>().size(), 0u);
}

TEST_F(EditorLayerTest, ThePickingRayIsToggledFromTheDebugMenu) {
    Gui.ChooseMainMenuItem("Debug", "Picking Ray");
    EXPECT_TRUE(Registry.ctx().get<DebugShowFlags>().PickingRay);
    Gui.ChooseMainMenuItem("Debug", "Picking Ray");
    EXPECT_FALSE(Registry.ctx().get<DebugShowFlags>().PickingRay);
}

TEST_F(EditorLayerTest, ThePhysicsLinesAreToggledFromTheDebugMenu) {
    // As the engine does: the menu makes them only when it opens.
    const auto wereShown{Registry.ctx().emplace<DebugShowFlags>().PhysicsLines};
    Gui.ChooseMainMenuItem("Debug", "Physics Lines");
    EXPECT_NE(Registry.ctx().get<DebugShowFlags>().PhysicsLines, wereShown);
}

TEST_F(EditorLayerTest, TheControlsAreShownFromTheHelpMenu) {
    Gui.ChooseMainMenuItem("Help", "Controls");
    EXPECT_TRUE(IsShown("Controls"));
}

TEST_F(EditorLayerTest, TheAboutPopupCanBeClosed) {
    Gui.ChooseMainMenuItem("Help", "About Vishengine");
    Gui.Frame(2);
    auto* const popup{ImGuiHarness::TopPopup()};
    ASSERT_NE(popup, nullptr);
    Gui.Activate(ImGuiPath{popup}.Str("Close"));
    EXPECT_EQ(ImGuiHarness::TopPopup(), nullptr);
}

TEST_F(EditorLayerTest, TheViewportIsNotHoveredWhenItIsHidden) {
    const auto center{ImGuiHarness::FindWindow("Scene")->Rect().GetCenter()};
    Gui.MoveMouse(center);
    ASSERT_TRUE(Registry.ctx().get<ScenePanelInputState>().IsHovered);
    Gui.ChooseMainMenuItem("View", "Scene");
    // The state left by the last frame in which the panel was drawn must not survive.
    Registry.ctx().get<ScenePanelInputState>().IsHovered = true;
    Gui.Frame();
    EXPECT_FALSE(Registry.ctx().get<ScenePanelInputState>().IsHovered);
}

TEST_F(EditorLayerTest, TheToolbarAndTheShortcutsShareTheGizmoState) {
    const auto entity{SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, -10.f}})};
    EditorSelection::Select(Registry, entity);
    Gui.Activate(ImGuiPath{ImGuiHarness::FindWindow("##EditorHost")}.Str("##Rotate"));
    EXPECT_NO_FATAL_FAILURE(Gui.Frame(3));
}

TEST_F(EditorLayerTest, ASelectionIsSharedByThePanels) {
    const auto entity{SceneTesting::MakeNode(Registry, Transform{{0.f, 0.f, -10.f}})};
    Registry.emplace<Name>(entity, "Entity");
    EditorSelection::Select(Registry, entity);
    Gui.Frame(2);
    // The inspector shows the selected entity: rename it there.
    Gui.EnterText(ImGuiPath{ImGuiHarness::FindWindow("Inspector")}.Int(static_cast<int>(entt::to_integral(entity))).Str("##Name"), "Renamed");
    EXPECT_EQ(Registry.get<Name>(entity).Value, "Renamed");
}

namespace {

// Stands in for a component of a game that refers to an entity.
struct Follower {
    entt::entity Leader{entt::null};
};

}

TEST_F(EditorLayerTest, AnEntityIsDraggedFromTheHierarchyToAField) {
    VE::Reflection::RegisterComponent<Follower>();
    const auto leader{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(leader, "Leader");
    const auto follower{SceneTesting::MakeNode(Registry)};
    Registry.emplace<Name>(follower, "Follower");
    Registry.emplace<Follower>(follower);
    EditorSelection::Select(Registry, follower);
    Gui.Frame(3);

    // Where to drop it, found before: while something is dragged ImGui says of no other item that the cursor is on it.
    auto* const inspector{ImGuiHarness::FindWindow("Inspector")};
    ASSERT_TRUE(Gui.Hover(ImGuiPath{inspector}.Int(static_cast<int>(entt::to_integral(follower))).Str("Follower").Str("Fields").Str("Leader").Str("None##value"), inspector));
    const auto field{ImGui::GetMousePos()};

    auto* const tree{ImGuiHarness::FindWindowContaining("##HierarchyTree")};
    ASSERT_TRUE(Gui.Hover(ImGuiPath{tree}.Ptr(reinterpret_cast<const void*>(static_cast<intptr_t>(entt::to_integral(leader)))), tree));
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    Gui.Frame(2);
    const auto start{ImGui::GetMousePos()};
    Gui.MoveMouse(ImVec2{start.x + 15.f, start.y + 15.f});
    EXPECT_EQ(EditorSelection::GetSelected(Registry), follower) << "the inspector still shows where to drop it";
    Gui.MoveMouse(field);
    ReleaseMouse();
    EXPECT_EQ(Registry.get<Follower>(follower).Leader, leader);
    EXPECT_EQ(EditorSelection::GetSelected(Registry), follower);
    entt::meta_reset<Follower>();
}

TEST_F(EditorLayerTest, ModelsCanBeDraggedBetweenTheDockedPanels) {
    const auto model{Assets.Write("cube.obj", "")};
    Gui.Activate(ImGuiPath{ImGuiHarness::FindWindow("Content Browser")}.Str("##ContentBrowserLayout").Str("Refresh"));
    DragTileTo(model, ImGuiHarness::FindWindow("Scene")->Rect().GetCenter());
    ReleaseMouse();
    Dispatcher.update<EditorEvents::ImportModelRequestedEvent>();
    EXPECT_THAT(ImportRequests, testing::ElementsAre(model));
}

TEST_F(EditorLayerTest, SurvivesWindowResizes) {
    for (const auto size : {ImVec2{800.f, 500.f}, ImVec2{200.f, 100.f}, ImVec2{2560.f, 1440.f}}) {
        ImGui::GetIO().DisplaySize = size;
        EXPECT_NO_FATAL_FAILURE(Gui.Frame(3));
    }
}
