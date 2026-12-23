#pragma once

#include <entt/entt.hpp>

#include <string>

/**
 * \brief How the panels of the editor call the entities.
 */
namespace EntityNames {

/**
 * \brief Finds a name to show for an entity.
 * \param registry The registry of the scene.
 * \param entity An entity of the registry.
 * \return Its name, or what it is when it has none.
 */
[[nodiscard]] std::string GetDisplayName(const entt::registry& registry, entt::entity entity);

}
