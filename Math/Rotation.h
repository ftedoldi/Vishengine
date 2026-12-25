#pragma once

#include <glm/gtc/quaternion.hpp>

namespace Math {

/**
 * \brief Finds the relative rotation between two: what turns something from one to the other, the shorter way around.
 * \param from The rotation before, of length 1.
 * \param to The rotation after, of length 1.
 * \return The rotation, by half a round at the most: its w is not negative. Its length is 1 but for rounding.
 */
[[nodiscard]] glm::quat FindRelativeRotation(glm::quat from, glm::quat to);

}
