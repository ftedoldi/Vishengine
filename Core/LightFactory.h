#pragma once

#include <entt/entt.hpp>

// The only places that know which components a light is made of.
namespace LightFactory {

// Adds a white PointLight to entity, together with its transform, its place in the hierarchy and the box to pick it with.
void AddPointLight(entt::registry& registry, entt::entity entity);

// Adds a DirectionalLight to entity, together with the components the renderer needs to use it
// (WorldTransform for its direction, ViewTransform and Projection for its shadow viewpoint).
// The default direction points down and away from the default camera, at a 60 degree angle.
void AddDirectionalLight(entt::registry& registry, entt::entity entity);

}
