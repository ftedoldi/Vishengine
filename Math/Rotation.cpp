#include "Rotation.h"

namespace Math {

glm::quat FindRelativeRotation(const glm::quat from, const glm::quat to) {
    const auto turn{to * glm::conjugate(from)};
    // The two quaternions of a rotation: the one of the turn of less than half a round.
    return turn.w < 0.f ? -turn : turn;
}

}
