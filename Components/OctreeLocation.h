#pragma once

#include "DataStructures/Octree.h"

#include <cstdint>

/**
 * \brief Where an entity is in the octree. Only the octree changes it.
 */
struct OctreeLocation {
    /**
     * \brief The node that has the entity, null when it was taken out of the tree.
     */
    OC::Node* Node{};

    /**
     * \brief The place of the entity in the entries of the node.
     */
    uint32_t Index{};
};
