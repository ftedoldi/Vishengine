#include "PickRequestSystem.h"

#include "Components/Camera/Camera.h"
#include "Components/DebugLine.h"
#include "Components/MeshNode.h"
#include "Components/PickingComponents.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Core/Raycaster.h"
#include "DataStructures/Octree.h"
#include "Editor/Components/EditorCameraTag.h"
#include "Editor/Resources/DebugDrawSettings.h"
#include "Editor/Resources/PendingSelection.h"
#include "Editor/Resources/PickingRayLine.h"
#include "Editor/Resources/ScenePanelInputState.h"
#include "Events/WindowEvents.h"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <optional>

namespace {

// The center of the clicked pixel, in normalized device coordinates. Nothing if the click is not for the viewport.
std::optional<glm::vec2> GetClickedPosition(const WindowsEvents::MousePressedEvent& mousePressed, const ScenePanelInputState& scenePanel) {
    if (mousePressed.Button != GLFW_MOUSE_BUTTON_LEFT || mousePressed.Action != GLFW_PRESS) {
        return std::nullopt;
    }

    // The gizmo can be placed outside the selected entity: without this check, using it would deselect the entity.
    // Not hovered: a popup or another panel is drawn over the viewport.
    if (scenePanel.IsGizmoActive || !scenePanel.IsHovered || scenePanel.Size.x <= 0.f || scenePanel.Size.y <= 0.f) {
        return std::nullopt;
    }

    const auto position{glm::vec2{mousePressed.XMousePosition, mousePressed.YMousePosition} - scenePanel.Position};
    if (position.x < 0.f || position.x > scenePanel.Size.x || position.y < 0.f || position.y > scenePanel.Size.y) {
        return std::nullopt;
    }

    const auto pixelCenter{glm::floor(position) + 0.5f};
    return glm::vec2{2.f * pixelCenter.x / scenePanel.Size.x - 1.f, 1.f - 2.f * pixelCenter.y / scenePanel.Size.y};
}

void ShowPickingRay(const Ray& ray, PickingRayLine& line, entt::registry& registry) {
    if (!registry.valid(line.Entity)) {
        line.Entity = registry.create();
    }
    registry.emplace_or_replace<DebugLine>(line.Entity, ray.Origin, ray.Origin + ray.MaxDistance * ray.Direction);
}

}

void PickRequestSystem::Update(entt::registry& registry) {
    // Created by the first update. Before looking for the others: adding a resource can move them.
    auto& context{registry.ctx()};
    context.emplace<PendingSelection>();
    context.emplace<PickingRayLine>();
    auto& pendingSelection{context.get<PendingSelection>()};
    auto& pickingRayLine{context.get<PickingRayLine>()};

    const auto* const debugDrawSettings{context.find<const DebugDrawSettings>()};
    const bool isRayShown{debugDrawSettings && debugDrawSettings->ShowPickingRay};
    if (!isRayShown && registry.valid(pickingRayLine.Entity)) {
        registry.remove<DebugLine>(pickingRayLine.Entity);
    }

    const auto* const scenePanel{context.find<const ScenePanelInputState>()};
    const auto* const octree{context.find<const Octree>()};
    if (!scenePanel || !octree) {
        return;
    }

    // The last click of the frame wins: the view goes from the last event to the first.
    std::optional<glm::vec2> clickedPosition{};
    for (const auto [entity, mousePressed] : registry.view<const WindowsEvents::MousePressedEvent>().each()) {
        clickedPosition = GetClickedPosition(mousePressed, *scenePanel);
        if (clickedPosition) {
            break;
        }
    }
    if (!clickedPosition) {
        return;
    }

    const auto cameras{registry.view<const Camera, const ViewTransform, const Projection, const EditorCameraTag>()};
    const auto camera{cameras.begin()};
    if (camera == cameras.end()) {
        return;
    }
    const auto [cameraSettings, viewTransform, projection]{cameras.get<const Camera, const ViewTransform, const Projection>(*camera)};

    const auto rayEyeSpace{glm::inverse(projection.Matrix) * glm::vec4{*clickedPosition, -1.f, 1.f}};
    const Transform cameraWorld{viewTransform.Value.Invert()};
    const glm::vec3 rayDirection{glm::normalize(cameraWorld.Rotation * glm::vec3{rayEyeSpace.x, rayEyeSpace.y, -1.f})};
    const Ray ray{cameraWorld.Position, rayDirection, cameraSettings.FarPlaneZDistance};

    // A new click replaces the one that has not been answered yet.
    if (registry.valid(pendingSelection.Request)) {
        registry.destroy(pendingSelection.Request);
    }
    pendingSelection.Request = registry.create();
    pendingSelection.BoxHit = octree->Raycast(ray, registry, [&registry](const entt::entity entity) { return !registry.all_of<MeshNode>(entity); });
    registry.emplace<PickRequest>(pendingSelection.Request, viewTransform.Value, projection.Matrix, *clickedPosition, scenePanel->Size);

    if (isRayShown) {
        ShowPickingRay(ray, pickingRayLine, registry);
    }
}
