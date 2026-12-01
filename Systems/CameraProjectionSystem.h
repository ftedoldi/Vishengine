#pragma once

#include <entt/entt.hpp>

// Keeps the projection of the cameras in sync with their settings and with the size of the viewport they render into. The cameras that
// do not render into any viewport keep the one they have.
// reads: Camera, RenderTarget, ViewportSizes (resource)
// writes: Projection
namespace CameraProjectionSystem {

void Update(entt::registry& registry);

}
