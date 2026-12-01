#pragma once

#include "Coordinates/Transform.h"
#include "DataStructures/Box.h"

#include "entt/entt.hpp"
#include "glm/fwd.hpp"

namespace CoordUtils {

    // The axis-aligned box that contains box after the transform.
    Box TransformBox(const Box& box, const Transform& transform);

    Box ComputeWorldSpaceBox(entt::entity entity, entt::registry& registry);

    glm::vec3 RotateVectorByQuaternion(glm::quat quaternion, glm::vec3 vector);

}