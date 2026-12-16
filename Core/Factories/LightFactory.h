#pragma once

#include <entt/entt.hpp>

// The only places that know which components a light is made of.
namespace LightFactory {

#pragma region Lights

/**
 * @brief Tells whether an entity can become a light.
 * @param registry Registry of the entity.
 * @param entity Entity to check.
 * @return False if the entity already is a point light or a directional light.
 */
[[nodiscard]] bool CanAddLight(const entt::registry& registry, entt::entity entity);

// Adds a white PointLight to entity, together with its transform, its place in the hierarchy and the box to pick it with.
void AddPointLight(entt::registry& registry, entt::entity entity);

// Adds a DirectionalLight to entity, together with its transform (the light shines along its -Z; the position does not matter), its
// place in the hierarchy and the components of its shadow viewpoint (ViewTransform and Projection).
// An entity without a transform points down and away from the default camera, at a 60 degree angle.
void AddDirectionalLight(entt::registry& registry, entt::entity entity);

#pragma endregion

}
