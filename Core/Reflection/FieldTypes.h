#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <string>

namespace VE::Reflection {

/**
 * \brief A list of types, for what is done once for each of them.
 * \tparam Types The types.
 */
template<typename... Types>
struct TypeList {};

/**
 * \brief The types of the fields that are one value. Who saves the fields and who shows them go through this list, so
 *  that one that can be saved can be edited too. An enum, an entity and a registered struct can be fields as well.
 */
using PlainFieldTypes = TypeList<bool, float, uint32_t, int32_t, glm::vec2, glm::vec3, glm::vec4, glm::uvec2, glm::uvec3, glm::quat, std::string>;

}
