#pragma once

#include <glm/gtc/quaternion.hpp>

namespace Math {

/**
 * \brief Finds what turns something from a rotation to another, the shorter way around.
 * \param from The rotation before, of length 1.
 * \param to The rotation after, of length 1.
 * \return The turn, by half a round at the most: its w is not negative. Its length is 1 but for rounding.
 */
[[nodiscard]] glm::quat FindTurn(glm::quat from, glm::quat to);

}
