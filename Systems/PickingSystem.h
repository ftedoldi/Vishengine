#pragma once

#include "DataStructures/Octree.h"
#include "Events/WindowEvents.h"
#include "Events/ScenePanelEvents.h"

#include "entt/entt.hpp"

#include <optional>

// Debug drawing options, stored in the registry context and toggled from the editor's Debug menu.
struct DebugDrawSettings {
    // Draw the last picking ray in the viewport.
    bool ShowPickingRay{false};
};

// Selects the entity clicked in the viewport: the closest between the mesh drawn under the cursor and the bounding boxes of
// the entities without meshes (e.g. lights). The mesh is found with a PickRequest, so the selection changes in the first
// update after the request has been answered.
class PickingSystem {
public:
    PickingSystem(Octree* octree, entt::dispatcher& dispatcher, entt::registry& registry);

    void Update();

    void DrawPickingRay() const;

private:
    void _onMouseButtonPressed(const WindowsEvents::MousePressedEvent& mousePressedEvent);

    void _onScenePanelResized(ScenePanelEvents::ScenePanelResizedEvent scenePanelResizedEvent);

    void _onScenePanelMouseMovedEvent(ScenePanelEvents::ScenePanelMouseMovedEvent scenePanelMouseMovedEvent);

    Octree* _octree{};

    entt::registry& _registry;

    // The PickRequest of the last click, until it is answered.
    entt::entity _pendingRequest{entt::null};

    // The entity without meshes under the cursor at the last click.
    std::optional<RaycastHit> _boxHit{};

    std::optional<std::pair<glm::vec3, glm::vec3>> _lastRay{};

    glm::vec2 _scenePanelMousePosition{};

    glm::vec2 _scenePanelSize{};
};