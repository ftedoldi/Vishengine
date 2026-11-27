#pragma once

#include "Events/EditorEvents.h"

#include <entt/entt.hpp>

// Keeps each camera's aspect ratio and projection in sync with the size of the viewport it renders into.
class CameraProjectionUpdaterSystem {
public:
    CameraProjectionUpdaterSystem(entt::registry& registry, entt::dispatcher& sceneDispatcher);

private:
    void _onViewportResized(EditorEvents::ViewportResizedEvent viewportResizedEvent) const;

    entt::registry& _registry;
};
