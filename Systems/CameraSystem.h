#pragma once

#include <entt/entt.hpp>

// Keeps the view frustum of the cameras up to date.
// reads: ViewTransform, Projection   writes: Camera (ViewFrustum)
namespace CameraSystem {

void Update(entt::registry& registry);

}
