#pragma once

#include "Coordinates/Transform.h"
#include "Core/Reflection/Annotations.h"

/**
 * \brief The transform of an entity, relative to its parent. Change it only with TransformUtils, or the world
 *  transform does not follow.
 */
struct VE_COMPONENT(.IsHiddenInInspector = true) RelativeTransform {
    Transform Value{};
};
