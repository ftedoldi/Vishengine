#include "PickingSystem.h"

#include "Components/Camera/Camera.h"
#include "Components/Camera/EditorCameraTag.h"
#include "Components/MeshNode.h"
#include "Components/PickingComponents.h"
#include "Core/Raycaster.h"
#include "Editor/EditorSelection.h"
#include "Editor/ScenePanelInputState.h"
#include "RenderingComponents/LineDrawer.h"

#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "GLFW/glfw3.h"
#include "imgui.h"
#include "ImGuizmo.h"
#include "glm/glm.hpp"


PickingSystem::PickingSystem(Octree* octree, entt::dispatcher& dispatcher, entt::registry& registry)
    : _octree{octree}, _registry{registry} {
    dispatcher.sink<WindowsEvents::MousePressedEvent>().connect<&PickingSystem::_onMouseButtonPressed>(this);
    dispatcher.sink<ScenePanelEvents::ScenePanelResizedEvent>().connect<&PickingSystem::_onScenePanelResized>(this);
    dispatcher.sink<ScenePanelEvents::ScenePanelMouseMovedEvent>().connect<&PickingSystem::_onScenePanelMouseMovedEvent>(this);
}

void PickingSystem::Update() {
    if (!_registry.valid(_pendingRequest)) {
        return;
    }
    const auto* const result{_registry.try_get<PickResult>(_pendingRequest)};
    if (!result) {
        return;
    }
    const auto meshHit{result->Hit};
    _registry.destroy(_pendingRequest);
    _pendingRequest = entt::null;

    const bool isMeshCloser{meshHit && (!_boxHit || meshHit->Distance <= _boxHit->Distance)};
    const auto& hit{isMeshCloser ? meshHit : _boxHit};
    // Clicking on empty space clears the selection, and so does an entity destroyed since the click.
    if (hit) {
        EditorSelection::Select(_registry, hit->Entity);
    } else {
        EditorSelection::Clear(_registry);
    }
}

void PickingSystem::DrawPickingRay() const {
    const auto* const settings{_registry.ctx().find<DebugDrawSettings>()};
    if (_lastRay && settings && settings->ShowPickingRay) {
        LineDrawer::Get().DrawLine(_lastRay->first, _lastRay->second);
    }
}

void PickingSystem::_onMouseButtonPressed(const WindowsEvents::MousePressedEvent& mousePressedEvent) {
    if (mousePressedEvent.Button != GLFW_MOUSE_BUTTON_LEFT || mousePressedEvent.Action != GLFW_PRESS) {
        return;
    }

    // If im hovering or using a guizmo (that can be placed outside the selected entity) skip the picking otherwise the entity would be deselected.
    if (ImGuizmo::IsOver() || ImGuizmo::IsUsing()) {
        return;
    }

    if (!_octree) {
        return;
    }

    // Only pick when the viewport itself is under the cursor (not a popup or another panel drawn over it).
    const auto* const inputState{_registry.ctx().find<ScenePanelInputState>()};
    if (!inputState || !inputState->IsHovered) {
        return;
    }

    if (_scenePanelSize.x <= 0.f || _scenePanelSize.y <= 0.f) {
        return;
    }

    // Check click is inside the scene viewport.
    const auto mouseX{static_cast<float>(mousePressedEvent.XMousePosition)};
    const auto mouseY{static_cast<float>(mousePressedEvent.YMousePosition)};
    if (mouseX < _scenePanelMousePosition.x || mouseX > _scenePanelMousePosition.x + _scenePanelSize.x ||
        mouseY < _scenePanelMousePosition.y || mouseY > _scenePanelMousePosition.y + _scenePanelSize.y) {
        return;
    }

    // Map the center of the clicked pixel to NDC relative to the scene panel.
    const auto pixelCenter{glm::floor(glm::vec2{mouseX, mouseY} - _scenePanelMousePosition) + 0.5f};
    const float xNDC{2.f * pixelCenter.x / _scenePanelSize.x - 1.f};
    const float yNDC{1.f - 2.f * pixelCenter.y / _scenePanelSize.y};

    const glm::vec4 rayClipSpace{xNDC, yNDC, -1.f, 1.f};

    const auto cameraView{_registry.view<Camera, ViewTransform, Projection, EditorCameraTag>()};

    cameraView.each([this, rayClipSpace](const Camera& camera, const ViewTransform& viewTransform, const Projection& projection) {
        const auto rayEyeSpace{glm::inverse(projection.Matrix) * rayClipSpace};
        const glm::vec3 rayEyeDir{rayEyeSpace.x, rayEyeSpace.y, -1.f};

        const Transform cameraWorld{viewTransform.Value.Invert()};
        const glm::vec3 rayOrigin{cameraWorld.Position};
        const glm::vec3 rayDir{glm::normalize(cameraWorld.Rotation * rayEyeDir)};

        const Ray ray{rayOrigin, rayDir, camera.FarPlaneZDistance};

        _lastRay = {rayOrigin, rayOrigin + camera.FarPlaneZDistance * rayDir};

        _boxHit = _octree->Raycast(ray, _registry, [this](const entt::entity entity) { return !_registry.all_of<MeshNode>(entity); });

        // A new click replaces the one that has not been answered yet.
        if (_registry.valid(_pendingRequest)) {
            _registry.destroy(_pendingRequest);
        }
        _pendingRequest = _registry.create();
        _registry.emplace<PickRequest>(_pendingRequest, viewTransform.Value, projection.Matrix, glm::vec2{rayClipSpace}, _scenePanelSize);
    });
}
void PickingSystem::_onScenePanelResized(const ScenePanelEvents::ScenePanelResizedEvent scenePanelResizedEvent) {
    _scenePanelSize = scenePanelResizedEvent.ScenePanelSize;
}

void PickingSystem::_onScenePanelMouseMovedEvent(const ScenePanelEvents::ScenePanelMouseMovedEvent scenePanelMouseMovedEvent) {
    _scenePanelMousePosition = scenePanelMouseMovedEvent.ScenePanelMousePosition;
}

