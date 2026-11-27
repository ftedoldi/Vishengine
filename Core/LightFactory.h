#pragma once

#include <entt/entt.hpp>

namespace LightFactory {

// Adds a DirectionalLight to entity, together with the components the renderer needs to use it
// (WorldTransform for its direction, ViewTransform and Projection for its shadow viewpoint).
// The default direction points down and away from the default camera, at a 60 degree angle.
void AddDirectionalLight(entt::registry& registry, entt::entity entity);

}
