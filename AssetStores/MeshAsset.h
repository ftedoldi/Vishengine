#pragma once

#include "DataStructures/Box.h"

#include <cstdint>

// Where the geometry of a mesh is, in the buffers shared by all the meshes.
struct MeshAsset {
    uint32_t BaseVertex{0};
    uint32_t VertexCount{0};
    uint32_t FirstIndex{0};
    uint32_t IndexCount{0};

    // Local space bounds.
    Box Bounds{};
};
