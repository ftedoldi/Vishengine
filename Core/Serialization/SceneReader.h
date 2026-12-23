#pragma once

#include <entt/entt.hpp>

#include <expected>
#include <string>
#include <vector>

namespace VE::Serialization {

/**
 * \brief Adds the entities of a scene that WriteScene() wrote, or that was written by hand. Each component is added as
 *  the inspector adds it, then gets the fields that the text has. What is not known is skipped, and the log says it.
 * \param registry The registry that gets the entities. The ones that it has stay. Its registered resources
 *  become the ones of the text, or the default when the text does not have them.
 * \param text The scene, in JSON.
 * \return The entities, in the order of the text, or why it is not a scene: then nothing is added.
 */
std::expected<std::vector<entt::entity>, std::string> ReadScene(entt::registry& registry, std::string text);

}
