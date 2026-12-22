#pragma once

#include "Coordinates/Transform.h"
#include "DataStructures/Box.h"

#include "entt/entt.hpp"
#include "glm/fwd.hpp"

namespace CoordUtils {

#pragma region Boxes

/**
 * \brief Finds the smallest box, aligned to the axes, that contains a box after a transform.
 * \param box The box, in the space of the transform.
 * \param transform The transform to apply to the box.
 * \return The box that contains it, in the space that the transform is in.
 */
Box TransformBox(const Box& box, const Transform& transform);

/**
 * \brief Finds where the box of an entity is in the world, as of the last update of the transforms.
 * \param entity An entity with a bounding box and a world transform.
 * \param registry The registry of the scene.
 * \return The box that contains the one of the entity, aligned to the axes of the world.
 */
Box ComputeWorldSpaceBox(entt::entity entity, const entt::registry& registry);

#pragma endregion

/**
 * \brief An orientation without roll, in degrees. With both at 0 it looks along the -Z of the world.
 */
struct PitchYaw {
    /**
     * \brief The elevation: -90 looks straight down.
     */
    float Pitch{};

    /**
     * \brief The heading: 90 looks to the right (+X).
     */
    float Yaw{};
};

#pragma region Rotations

/**
 * \brief Finds where a rotation looks.
 * \param rotation The rotation. Its roll is ignored.
 * \return The pitch, from -90 to 90, and the yaw, from -180 to 180.
 */
PitchYaw GetPitchYaw(glm::quat rotation);

/**
 * \brief Makes the rotation that looks somewhere, without roll.
 * \param pitchYaw Where to look.
 * \return The rotation.
 */
glm::quat MakeRotation(const PitchYaw& pitchYaw);

#pragma endregion

}