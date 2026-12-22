#pragma once

#include "Coordinates/Transform.h"

/**
 * \brief The transform of an entity in the world, as of the last update of the transforms. It is computed: move the
 *  entity with TransformUtils.
 */
struct WorldTransform {
    Transform Value{};
};