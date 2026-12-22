#pragma once

#include "DataStructures/Box.h"

/**
 * \brief The box of an entity, in the space of the entity: what it is found by in the scene, e.g. to pick it.
 */
struct BoundingBox {
    Box Box{};
};