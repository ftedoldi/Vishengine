#pragma once

#include <entt/entt.hpp>

#include <expected>
#include <string>

namespace VE::Serialization {

/**
 * \brief Writes a scene as a text that ReadScene() can read: the registered components of its entities, the parents
 *  before their children. What has a NotSavedTag is left out, with its children.
 * \param registry The registry of the scene.
 * \return The text, in JSON, or why it could not be written.
 */
[[nodiscard]] std::expected<std::string, std::string> WriteScene(const entt::registry& registry);

}
