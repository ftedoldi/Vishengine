#pragma once

#include "DataStructures/Octree.h"

#include <cstdint>

// Where an entity is in the octree. Managed by Octree.
struct OctreeLocation {
    OC::Node* Node{};

    // Index in the entries of the node.
    uint32_t Index{};
};
