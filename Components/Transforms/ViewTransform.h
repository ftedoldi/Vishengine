#pragma once

#include "Coordinates/Transform.h"

/**
 * \brief The transform from the world to the space of a camera, or of where the shadows of a light are seen from. It
 *  follows the entity: only the engine changes it.
 */
struct ViewTransform {
    Transform Value{};
};