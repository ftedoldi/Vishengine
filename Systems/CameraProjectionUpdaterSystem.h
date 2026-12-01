#pragma once

#include <entt/entt.hpp>

// Keeps the projection of the cameras in sync with their settings and with the size of the viewport they render into.
// reads: Camera, RenderTarget, ViewportSizes (resource)
// writes: AspectRatio, Projection
namespace CameraProjectionUpdaterSystem {

void Update(entt::registry& registry);

}
