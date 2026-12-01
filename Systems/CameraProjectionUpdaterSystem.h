#pragma once

#include <entt/entt.hpp>

// Keeps the projection of the cameras in sync with their settings and with the size of the viewport they render into.
// reads: RenderTarget, ViewportSizes (resource)   writes: Camera (AspectRatio), Projection
namespace CameraProjectionUpdaterSystem {

void Update(entt::registry& registry);

}
