#pragma once

#include "Coordinates/Transform.h"

/**
 * \brief The transform of an entity, relative to its parent. Change it only with TransformUtils, or the world
 *  transform does not follow.
 */
struct RelativeTransform {
    Transform Value{};
};