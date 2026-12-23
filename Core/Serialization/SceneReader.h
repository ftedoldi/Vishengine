#pragma once

#include <entt/entt.hpp>

#include <expected>
#include <string>

namespace VE::Serialization {

/**
 * \brief Adds the entities of a scene that WriteScene() wrote, or that was written by hand. Each component is added as
 *  the inspector adds it, then gets the fields that the text has. What is not known is skipped, and the log says it.
 * \param registry The registry that gets the entities. The ones that it has stay, and the resources of the text take the
 *  place of its own.
 * \param text The scene, in JSON.
 * \return Nothing, or why the text is not a scene: then nothing is added.
 */
std::expected<void, std::string> ReadScene(entt::registry& registry, std::string text);

}
