#include "ToolbarPanel.h"

#include "Editor/EditorEvents.h"
#include "Editor/Resources/SceneBeforePlay.h"
#include "Editor/UI/EditorWidgets.h"
#include "Resources/SimulationSettings.h"

#include "imgui.h"

namespace {

void VerticalSeparator() {
    ImGui::SameLine();
    const ImVec2 position{ImGui::GetCursorScreenPos()};
    const float height{ImGui::GetFrameHeight()};
    ImGui::GetWindowDrawList()->AddLine(ImVec2{position.x, position.y + height * 0.2f},
                                        ImVec2{position.x, position.y + height * 0.8f},
                                        ImGui::GetColorU32(ImGuiCol_Separator), 1.f);
    ImGui::Dummy(ImVec2{1.f, height});
    ImGui::SameLine();
}

}

ToolbarPanel::ToolbarPanel(EditorState& editorState) : _editorState{editorState} {}

float ToolbarPanel::GetHeight() {
    return ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y;
}

void ToolbarPanel::Draw(entt::dispatcher& dispatcher, entt::registry& registry) {
    using EditorWidgets::Icon;
    using EditorWidgets::IconButton;

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{4.f, 0.f});
    ImGui::SetCursorPos(ImVec2{ImGui::GetCursorPosX() + ImGui::GetStyle().WindowPadding.x, ImGui::GetCursorPosY() + ImGui::GetStyle().WindowPadding.y * 0.5f});

    // Gizmo tools.
    auto& operation{_editorState.GizmoOperation};
    if (IconButton("##Translate", Icon::Translate, "Move (W)", operation == ImGuizmo::TRANSLATE)) {
        operation = ImGuizmo::TRANSLATE;
    }
    ImGui::SameLine();
    if (IconButton("##Rotate", Icon::Rotate, "Rotate (E)", operation == ImGuizmo::ROTATE)) {
        operation = ImGuizmo::ROTATE;
    }
    ImGui::SameLine();
    if (IconButton("##Scale", Icon::Scale, "Scale (R)", operation == ImGuizmo::SCALEU)) {
        operation = ImGuizmo::SCALEU;
    }

    VerticalSeparator();

    auto& mode{_editorState.GizmoMode};
    const bool isWorld{mode == ImGuizmo::WORLD};
    if (IconButton("##Space", isWorld ? Icon::World : Icon::Local,
                   isWorld ? "World space (T to switch to local space)" : "Local space (T to switch to world space)")) {
        mode = isWorld ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s   Hold Ctrl to snap", isWorld ? "World" : "Local");

    // Play controls, centered.
    const float buttonSize{ImGui::GetFrameHeight()};
    const float playControlsWidth{buttonSize * 4.f + ImGui::GetStyle().ItemSpacing.x * 3.f};
    ImGui::SameLine((ImGui::GetWindowWidth() - playControlsWidth) * 0.5f);
    auto* const simulation{registry.ctx().find<SimulationSettings>()};
    ImGui::BeginDisabled(!simulation);
    const bool isPaused{!simulation || simulation->IsPaused};
    if (IconButton("##Play", Icon::Play, "Run the simulation", !isPaused)) {
        simulation->IsPaused = false;
    }
    ImGui::SameLine();
    if (IconButton("##Pause", Icon::Pause, "Pause the simulation", simulation && isPaused)) {
        simulation->IsPaused = true;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!isPaused);
    if (IconButton("##Step", Icon::Step, "One step of the simulation (while paused)")) {
        ++simulation->PendingSteps;
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    const auto* const sceneBeforePlay{registry.ctx().find<const SceneBeforePlay>()};
    ImGui::BeginDisabled(!sceneBeforePlay || !sceneBeforePlay->Copy);
    if (IconButton("##Stop", Icon::Stop, "End the simulation, and go back to the scene as it was before it")) {
        dispatcher.enqueue<EditorEvents::StopRequestedEvent>();
    }
    ImGui::EndDisabled();

    ImGui::PopStyleVar();
}
