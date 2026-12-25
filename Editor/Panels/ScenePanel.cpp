#include "ScenePanel.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Editor/Components/EditorCameraTag.h"
#include "Editor/Components/FlySpeed.h"
#include "Components/DeadTag.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Editor/UI/EditorDragDrop.h"
#include "Editor/EditorSelection.h"
#include "Core/TransformUtils.h"
#include "Editor/UI/EditorTheme.h"
#include "Math/Math.h"
#include "Editor/EditorEvents.h"
#include "Resources/ViewportSizes.h"
#include "Editor/Resources/ScenePanelInputState.h"

#include "ImGuizmo.h"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/quaternion.hpp"
#include "glm/gtc/type_ptr.hpp"
#include "imgui.h"

#include <array>
#include <cmath>
#include <format>

namespace {

// The same projection with the depth that grows with the distance: ImGuizmo leaves out by it what is behind the camera.
glm::mat4 WithGrowingDepth(glm::mat4 projection) {
    for (int column{0}; column < 4; ++column) {
        projection[column].z = projection[column].w - projection[column].z;
    }
    return projection;
}

}

ScenePanel::ScenePanel(const FramebufferStore* const framebuffers, ImageTextures* const textures, const Handle<Framebuffer> viewport, EditorState& editorState)
    : _framebuffers{framebuffers}, _textures{textures}, _viewport{viewport}, _editorState{editorState} {}

void ScenePanel::OnRender(entt::dispatcher& dispatcher, entt::registry& registry) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.f, 0.f});
    constexpr ImGuiWindowFlags flags{ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse};
    const bool isOpen{ImGui::Begin("Scene", &IsVisible, flags)};
    ImGui::PopStyleVar();
    if (!isOpen) {
        ImGui::End();
        return;
    }

    const ImVec2 contentPosition{ImGui::GetCursorScreenPos()};
    const ImVec2 contentSize{ImGui::GetContentRegionAvail()};
    if (contentSize.x < 1.f || contentSize.y < 1.f) {
        ImGui::End();
        return;
    }

    _updateViewportSize(contentSize, registry);

    const auto* const framebuffer{_framebuffers->Get(_viewport)};
    ImGui::Image(_textures->Get(framebuffer->GetColorImage()), contentSize, ImVec2{0.f, 0.f}, ImVec2{1.f, 1.f});

    auto& inputState{registry.ctx().emplace<ScenePanelInputState>()};
    // Of the mouse alone: otherwise it is not hovered any more when an arrow key moves the keyboard focus of ImGui.
    inputState.IsHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride);
    inputState.HasKeyboard = inputState.IsHovered && !ImGui::GetIO().WantTextInput;
    inputState.Position = {contentPosition.x, contentPosition.y};
    inputState.Size = {contentSize.x, contentSize.y};

    // The import creates entities, which must not happen while the panels are drawn.
    if (const auto modelPath{EditorDragDrop::AcceptModel()}) {
        dispatcher.enqueue<EditorEvents::ImportModelRequestedEvent>({*modelPath});
    }

    _handleShortcuts(registry);
    inputState.IsGizmoActive = _drawGizmo(contentPosition, contentSize, registry);
    _drawOverlay(contentPosition, registry);

    ImGui::End();
}

void ScenePanel::_updateViewportSize(const ImVec2 contentSize, entt::registry& registry) {
    // The framebuffer matches the panel in physical pixels (on some platforms they differ from window coordinates).
    const ImVec2 framebufferScale{ImGui::GetIO().DisplayFramebufferScale};
    _framebufferSize = {static_cast<int>(std::round(contentSize.x * framebufferScale.x)), static_cast<int>(std::round(contentSize.y * framebufferScale.y))};
    registry.ctx().emplace<ViewportSizes>().Sizes[_viewport] = _framebufferSize;
}

void ScenePanel::_handleShortcuts(entt::registry& registry) {
    const bool isActive{ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) || ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)};
    // While the right mouse button is held the camera flies with W/A/S/D/Q/E: no shortcut then.
    if (!isActive || ImGui::GetIO().WantTextInput || ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
        return;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_W, false)) {
        _editorState.GizmoOperation = ImGuizmo::TRANSLATE;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_E, false)) {
        _editorState.GizmoOperation = ImGuizmo::ROTATE;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) {
        _editorState.GizmoOperation = ImGuizmo::SCALE;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_T, false)) {
        _editorState.GizmoMode = _editorState.GizmoMode == ImGuizmo::WORLD ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        EditorSelection::Clear(registry);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        if (const auto selected{EditorSelection::GetSelected(registry)}; selected != entt::null) {
            registry.emplace_or_replace<DeadTag>(selected);
        }
    }
}

bool ScenePanel::_drawGizmo(const ImVec2 position, const ImVec2 size, entt::registry& registry) const {
    const auto selected{EditorSelection::GetSelected(registry)};
    // Only entities with a relative transform can be moved.
    if (selected == entt::null || !registry.all_of<RelativeTransform, WorldTransform>(selected)) {
        return false;
    }

    const auto cameraView{registry.view<const EditorCameraTag, const Projection, const ViewTransform>()};
    if (cameraView.begin() == cameraView.end()) {
        return false;
    }
    const auto cameraEntity{*cameraView.begin()};
    const auto projectionMatrix{WithGrowingDepth(cameraView.get<const Projection>(cameraEntity).Matrix)};
    const auto viewMatrix{cameraView.get<const ViewTransform>(cameraEntity).Value.ToMatrix()};
    glm::mat4 worldMatrix{registry.get<WorldTransform>(selected).Value.ToMatrix()};

    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
    ImGuizmo::SetRect(position.x, position.y, size.x, size.y);

    // Hold Ctrl to snap.
    const bool snap{ImGui::GetIO().KeyCtrl};
    float snapValue{_editorState.TranslationSnap};
    if (_editorState.GizmoOperation == ImGuizmo::ROTATE) {
        snapValue = _editorState.RotationSnapDegrees;
    } else if (_editorState.GizmoOperation == ImGuizmo::SCALE) {
        snapValue = _editorState.ScaleSnap;
    }
    const std::array snapValues{snapValue, snapValue, snapValue};

    // An entity is scaled along its own axes, or it would be skewed.
    const auto mode{_editorState.GizmoOperation == ImGuizmo::SCALE ? ImGuizmo::LOCAL : _editorState.GizmoMode};
    const bool isManipulated{ImGuizmo::Manipulate(glm::value_ptr(viewMatrix), glm::value_ptr(projectionMatrix), _editorState.GizmoOperation,
                                                  mode, glm::value_ptr(worldMatrix), nullptr, snap ? snapValues.data() : nullptr)};
    const bool isActive{ImGuizmo::IsOver() || ImGuizmo::IsUsing()};
    if (!isManipulated) {
        return isActive;
    }

    // Decompose the new world matrix.
    const std::array axes{glm::vec3{worldMatrix[0]}, glm::vec3{worldMatrix[1]}, glm::vec3{worldMatrix[2]}};
    const glm::vec3 axisLengths{glm::length(axes[0]), glm::length(axes[1]), glm::length(axes[2])};
    // A scale of zero has no rotation to recover.
    if (Math::IsNearlyZero(axisLengths.x) || Math::IsNearlyZero(axisLengths.y) || Math::IsNearlyZero(axisLengths.z)) {
        return isActive;
    }
    const glm::mat3 rotationMatrix{axes[0] / axisLengths.x, axes[1] / axisLengths.y, axes[2] / axisLengths.z};
    const Transform newWorldTransform{glm::vec3{worldMatrix[3]},
                                      glm::normalize(glm::quat_cast(rotationMatrix)),
                                      axisLengths};

    TransformUtils::SetWorldTransform(registry, selected, newWorldTransform);
    return isActive;
}

void ScenePanel::_drawOverlay(const ImVec2 position, const entt::registry& registry) const {
    float cameraSpeed{0.f};
    // Plain entity iteration: MSVC 14.5x fails to compile EnTT's each() structured bindings on views with tag types.
    const auto cameraView{registry.view<const FlySpeed, const EditorCameraTag, const ActiveCameraTag>()};
    for (const auto entity : cameraView) {
        cameraSpeed = cameraView.get<const FlySpeed>(entity).Value;
    }

    const auto text{std::format("{:.0f} FPS   {} x {}   Camera speed {:.1f}", ImGui::GetIO().Framerate,
                                _framebufferSize.x, _framebufferSize.y, cameraSpeed)};

    constexpr ImVec2 padding{8.f, 4.f};
    constexpr ImVec2 margin{8.f, 8.f};
    const ImVec2 textSize{ImGui::CalcTextSize(text.c_str())};
    const ImVec2 boxMin{position.x + margin.x, position.y + margin.y};
    const ImVec2 boxMax{boxMin.x + textSize.x + padding.x * 2.f, boxMin.y + textSize.y + padding.y * 2.f};

    auto* const drawList{ImGui::GetWindowDrawList()};
    drawList->AddRectFilled(boxMin, boxMax, ImGui::ColorConvertFloat4ToU32(EditorTheme::Colors::Overlay), 4.f);
    drawList->AddText(ImVec2{boxMin.x + padding.x, boxMin.y + padding.y},
                      ImGui::ColorConvertFloat4ToU32(EditorTheme::Colors::TextMuted), text.c_str());
}
