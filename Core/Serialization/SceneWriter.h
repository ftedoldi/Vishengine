#pragma once

#include <entt/entt.hpp>

#include <expected>
#include <string>
#include <vector>

namespace VE::Serialization {

/**
 * \brief Finds the entities that a scene is made of: the ones with a registered component. What has a NotSavedTag is
 *  left out, with its children.
 * \param registry The registry of the scene.
 * \return The entities, each followed by its children.
 */
[[nodiscard]] std::vector<entt::entity> CollectSceneEntities(const entt::registry& registry);

/**
 * \brief Writes a scene as a text that ReadScene() can read: its registered resources, and the registered components of
 *  CollectSceneEntities(). What cannot be written is left out, and the log says it.
 * \param registry The registry of the scene.
 * \return The text, in JSON, or why it could not be written.
 */
[[nodiscard]] std::expected<std::string, std::string> WriteScene(const entt::registry& registry);

}
