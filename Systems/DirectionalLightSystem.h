#pragma once

#include <entt/entt.hpp>

// Moves the shadow viewpoint of the directional lights so that it follows the active camera, and updates its projection.
// Every frame: it depends on the camera, which moves on its own, and on settings that can be edited at any time.
// reads: Camera, ActiveCameraTag, DirectionalLight   writes: WorldTransform, ViewTransform, Projection (of the lights)
namespace DirectionalLightSystem {

void Update(entt::registry& registry);

}
