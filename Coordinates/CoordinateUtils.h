#pragma once

#include "Coordinates/Transform.h"
#include "DataStructures/Box.h"

#include "entt/entt.hpp"
#include "glm/fwd.hpp"

namespace CoordUtils {

#pragma region Boxes

// The axis-aligned box that contains box after the transform.
Box TransformBox(const Box& box, const Transform& transform);

Box ComputeWorldSpaceBox(entt::entity entity, const entt::registry& registry);

#pragma endregion

// An orientation without roll, in degrees. With both at 0 the forward (-Z) is the world one.
struct PitchYaw {
    // Elevation: -90 looks straight down.
    float Pitch{};
    // Heading: 90 looks to the right (+X).
    float Yaw{};
};

#pragma region Rotations

// Any roll is ignored.
PitchYaw GetPitchYaw(glm::quat rotation);

glm::quat MakeRotation(const PitchYaw& pitchYaw);

#pragma endregion

}