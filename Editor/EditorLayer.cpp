#include "EditorLayer.h"

#include "Editor/Panels/IPanel.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"
#include "Events/ApplicationEvents.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Resources/PhysicsSettings.h"

#include "imgui.h"
#include "imgui_internal.h"

namespace {

void BuildDefaultDockLayout(const ImGuiID dockId, const ImVec2 size) {
    ImGui::DockBuilderRemoveNode(dockId);
    ImGui::DockBuilderAddNode(dockId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockId, size);

    // Bottom: console | content browser.
    ImGuiID dockBottom{};
    ImGuiID dockMiddle{};
    ImGui::DockBuilderSplitNode(dockId, ImGuiDir_Down, 0.27f, &dockBottom, &dockMiddle);

    ImGuiID dockConsole{};
    ImGuiID dockContent{};
    ImGui::DockBuilderSplitNode(dockBottom, ImGuiDir_Left, 0.45f, &dockConsole, &dockContent);

    // Middle row: hierarchy | scene | inspector.
    ImGuiID dockHierarchy{};
    ImGuiID dockCenterRight{};
    ImGui::DockBuilderSplitNode(dockMiddle, ImGuiDir_Left, 0.18f, &dockHierarchy, &dockCenterRight);

    ImGuiID dockInspector{};
    ImGuiID dockScene{};
    ImGui::DockBuilderSplitNode(dockCenterRight, ImGuiDir_Right, 0.27f, &dockInspector, &dockScene);

    ImGui::DockBuilderDockWindow("Hierarchy", dockHierarchy);
    ImGui::DockBuilderDockWindow("Scene", dockScene);
    ImGui::DockBuilderDockWindow("Inspector", dockInspector);
    ImGui::DockBuilderDockWindow("Console", dockConsole);
    ImGui::DockBuilderDockWindow("Content Browser", dockContent);

    // The viewport has a single window: no tab bar needed.
    if (auto* const sceneNode{ImGui::DockBuilderGetNode(dockScene)}) {
        sceneNode->LocalFlags |= ImGuiDockNodeFlags_AutoHideTabBar;
    }

    ImGui::DockBuilderFinish(dockId);
}

void ControlRow(const char* const action, const char* const keys) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextColored(EditorTheme::Colors::TextMuted, "%s", action);
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(keys);
}

}

EditorLayer::EditorLayer(const FramebufferStore* const framebuffers, ImageTextures* const textures, const EditorViewports& viewports,
                         const std::filesystem::path& assetsRoot)
    : _sceneFileMenu{assetsRoot},
      _toolbar{_editorState},
      _scene{framebuffers, textures, viewports.Scene, _editorState},
      _contentBrowser{assetsRoot},
      _debugFramebufferPanel{framebuffers, textures, viewports.CullingDebug} {}

void EditorLayer::OnRender(entt::dispatcher& dispatcher, entt::registry& registry) {
    // The scene panel sets them again if it is visible.
    auto& scenePanelState{registry.ctx().emplace<ScenePanelInputState>()};
    scenePanelState.IsHovered = false;
    scenePanelState.IsGizmoActive = false;

    _drawMenuBar(dispatcher, registry);
    _drawDockSpace(dispatcher, registry);

    // Panels are closed from their tab (and reopened from the View menu): hide the extra close button of dock nodes.
    ImGuiWindowClass panelClass{};
    panelClass.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoCloseButton;
    const auto renderPanel{[&](IPanel& panel) {
        if (panel.IsVisible) {
            ImGui::SetNextWindowClass(&panelClass);
            panel.OnRender(dispatcher, registry);
        }
    }};

    renderPanel(_hierarchy);
    renderPanel(_scene);
    renderPanel(_inspector);
    renderPanel(_console);
    renderPanel(_contentBrowser);
    renderPanel(_debugFramebufferPanel);
    _debugFramebufferPanel.Update(registry);
    renderPanel(_profiler);

    _sceneFileMenu.Update(dispatcher, registry);
    _drawControlsWindow();
    _drawAboutPopup();
}

void EditorLayer::_drawMenuBar(entt::dispatcher& dispatcher, entt::registry& registry) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ImGui::GetStyle().FramePadding.x, 6.f});
    const bool isMenuBarOpen{ImGui::BeginMainMenuBar()};
    ImGui::PopStyleVar();
    if (!isMenuBarOpen) {
        return;
    }

    if (ImGui::BeginMenu("File")) {
        _sceneFileMenu.DrawItems(dispatcher, registry);
        ImGui::Separator();
        if (ImGui::MenuItem("Exit", "Alt+F4")) {
            dispatcher.enqueue<ApplicationEvents::ExitRequestedEvent>();
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Hierarchy", nullptr, &_hierarchy.IsVisible);
        ImGui::MenuItem("Scene", nullptr, &_scene.IsVisible);
        ImGui::MenuItem("Inspector", nullptr, &_inspector.IsVisible);
        ImGui::MenuItem("Console", nullptr, &_console.IsVisible);
        ImGui::MenuItem("Content Browser", nullptr, &_contentBrowser.IsVisible);
        ImGui::Separator();
        if (ImGui::MenuItem("Reset Layout")) {
            _hierarchy.IsVisible = _scene.IsVisible = _inspector.IsVisible = true;
            _console.IsVisible = _contentBrowser.IsVisible = true;
            _editorState.ResetLayoutRequested = true;
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Debug")) {
        ImGui::MenuItem("Profiler", nullptr, &_profiler.IsVisible);
        ImGui::MenuItem("Culling Debug View", nullptr, &_debugFramebufferPanel.IsVisible);
        ImGui::Separator();
        // Like the Show menu of a viewport: what the debug lines show.
        ImGui::TextDisabled("Show");
        auto& showFlags{registry.ctx().emplace<DebugShowFlags>()};
        ImGui::MenuItem("Physics Lines", nullptr, &showFlags.PhysicsLines);
        ImGui::SetItemTooltip("A line along each constraint, a cross on each particle that collides, the colliders");
        ImGui::MenuItem("Picking Ray", nullptr, &showFlags.PickingRay);
        ImGui::EndMenu();
    }

    // How the physics simulates: read by it at every frame.
    if (auto* const physicsSettings{registry.ctx().find<PhysicsSettings>()}; physicsSettings && ImGui::BeginMenu("Physics")) {
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.f);
        ImGui::DragFloat3("Gravity", &physicsSettings->Gravity.x, 0.05f, -100.f, 100.f, "%.2f");
        constexpr uint32_t fewestSubsteps{1};
        constexpr uint32_t mostSubsteps{100};
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.f);
        ImGui::DragScalar("Substeps", ImGuiDataType_U32, &physicsSettings->Substeps, 0.1f, &fewestSubsteps, &mostSubsteps, "%u", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("In how many parts a step is divided: more is stiffer and more accurate, and costs as much more");
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.f);
        ImGui::DragScalar("Max Substeps", ImGuiDataType_U32, &physicsSettings->MaxSubsteps, 0.1f, &fewestSubsteps, &mostSubsteps, "%u", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("Up to how many in a step where a collider goes faster than a cloth that collides with itself can follow. No more than Substeps: never");
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.f);
        ImGui::SliderFloat("Friction", &physicsSettings->Friction, 0.f, 2.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("How hard a contact holds what slides along it: 0 is ice, 0.5 wood on wood, 1 rubber");
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.f);
        ImGui::SliderFloat("Restitution", &physicsSettings->Restitution, 0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("How much of the speed of an impact a contact gives back: 0 does not bounce");
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help")) {
        ImGui::MenuItem("Controls", nullptr, &_showControls);
        ImGui::Separator();
        if (ImGui::MenuItem("About Vishengine")) {
            _openAboutPopup = true;
        }
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

void EditorLayer::_drawDockSpace(entt::dispatcher& dispatcher, entt::registry& registry) {
    // A full-screen host window below the menu bar: the toolbar at the top, the dock space below it.
    const ImGuiViewport* const viewport{ImGui::GetMainViewport()};
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    constexpr ImGuiWindowFlags hostFlags{ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus};

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.f, 0.f});
    ImGui::PushStyleColor(ImGuiCol_WindowBg, EditorTheme::Colors::BackgroundDark);
    ImGui::Begin("##EditorHost", nullptr, hostFlags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);

    _toolbar.Draw(dispatcher, registry);
    ImGui::SetCursorPosY(ToolbarPanel::GetHeight() + ImGui::GetStyle().WindowPadding.y * 0.5f);

    const ImGuiID dockId{ImGui::GetID("EditorDockSpace")};
    // The default layout is built on first launch (no saved layout) and when the user resets it.
    if (const auto* const node{ImGui::DockBuilderGetNode(dockId)}; !node || node->IsLeafNode() || _editorState.ResetLayoutRequested) {
        const ImVec2 available{ImGui::GetContentRegionAvail()};
        BuildDefaultDockLayout(dockId, available);
        _editorState.ResetLayoutRequested = false;
    }
    ImGui::DockSpace(dockId, ImVec2{0.f, 0.f}, ImGuiDockNodeFlags_None);

    ImGui::End();
}

void EditorLayer::_drawControlsWindow() {
    if (!_showControls) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2{ImGui::GetFontSize() * 26.f, 0.f}, ImGuiCond_Appearing);
    const ImGuiViewport* const viewport{ImGui::GetMainViewport()};
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2{0.5f, 0.5f});
    if (ImGui::Begin("Controls", &_showControls, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_AlwaysAutoResize)) {
        constexpr ImGuiTableFlags flags{ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings};

        ImGui::SeparatorText("Viewport camera");
        if (ImGui::BeginTable("##CameraControls", 2, flags)) {
            ControlRow("Look around", "Hold right mouse button");
            ControlRow("Fly", "Right mouse button + W A S D");
            ControlRow("Up / down", "Right mouse button + E / Q");
            ControlRow("Change fly speed", "Right mouse button + mouse wheel");
            ControlRow("Pan", "Hold middle mouse button");
            ControlRow("Zoom", "Mouse wheel");
            ImGui::EndTable();
        }

        ImGui::SeparatorText("Editing");
        if (ImGui::BeginTable("##EditingControls", 2, flags)) {
            ControlRow("Select", "Left click (viewport or hierarchy)");
            ControlRow("Clear selection", "Esc (viewport)");
            ControlRow("Move / Rotate / Scale", "W / E / R");
            ControlRow("World / local space", "T");
            ControlRow("Snap while dragging", "Hold Ctrl");
            ControlRow("Delete selection", "Del");
            ControlRow("Refer to an entity in a field", "Drag it from the Hierarchy to the field");
            ControlRow("Save the scene", "Ctrl + S");
            ControlRow("Open a scene", "Double-click it in the Content Browser");
            ControlRow("Add a model to the scene", "Drag it from the Content Browser, or double-click it");
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

void EditorLayer::_drawAboutPopup() {
    if (_openAboutPopup) {
        ImGui::OpenPopup("About Vishengine");
        _openAboutPopup = false;
    }

    const ImGuiViewport* const viewport{ImGui::GetMainViewport()};
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2{0.5f, 0.5f});
    if (ImGui::BeginPopupModal("About Vishengine", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::PushFont(nullptr, EditorTheme::FontSize * 1.6f);
        ImGui::TextUnformatted("Vishengine");
        ImGui::PopFont();
        ImGui::TextColored(EditorTheme::Colors::TextMuted, "A C++26 / Vulkan 1.3 engine with an ECS architecture.");
        ImGui::Spacing();
        ImGui::Text("Dear ImGui %s", IMGUI_VERSION);
        ImGui::TextColored(EditorTheme::Colors::TextMuted, "Built with EnTT, GLFW, GLM, Assimp, ImGuizmo and stb.");
        ImGui::Spacing();
        if (ImGui::Button("Close", ImVec2{ImGui::GetFontSize() * 8.f, 0.f}) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
