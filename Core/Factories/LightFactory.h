#pragma once

#include <entt/entt.hpp>

/**
 * \brief The only place that knows which components a light is made of.
 */
namespace LightFactory {

#pragma region Lights

/**
 * \brief Tells whether an entity can become a light. An entity is one light at the most.
 * \param registry The registry of the scene.
 * \param entity The entity.
 * \return False when the entity already is a point light or a directional one.
 */
[[nodiscard]] bool CanAddLight(const entt::registry& registry, entt::entity entity);

/**
 * \brief Makes an entity a white point light, which has a place in the hierarchy and a small box to pick it with.
 * \param registry The registry of the scene.
 * \param entity The entity to make a light. One without a transform gets one at the origin.
 */
void AddPointLight(entt::registry& registry, entt::entity entity);

/**
 * \brief Gives an entity a point light that shines only in a cone. A new entity gets a transform that points down.
 * \param registry The registry of the scene.
 * \param entity The entity.
 */
void AddSpotLight(entt::registry& registry, entt::entity entity);

/**
 * \brief Makes an entity a directional light, black until it is given its colors. It shines along its -Z, and can cast
 *  shadows: see RenderTargetFactory.
 * \param registry The registry of the scene.
 * \param entity The entity to make a light. One without a transform points down, 60 degrees below the -Z of the world.
 */
void AddDirectionalLight(entt::registry& registry, entt::entity entity);

#pragma endregion

}
