#pragma once

#include <entt/entt.hpp>

// Computes the shadow viewpoint of the directional lights: it follows the active camera, so that the shadow map always covers the
// area around it. Every frame: the camera moves on its own, and the settings can be edited at any time.
// The WorldTransform of the light is not changed: its position does not matter.
// reads: Camera, ActiveCameraTag, DirectionalLight, WorldTransform
// writes: ViewTransform (of the lights), Projection (of the lights)
namespace DirectionalLightSystem {

void Update(entt::registry& registry);

}
