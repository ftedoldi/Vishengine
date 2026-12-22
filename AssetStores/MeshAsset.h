#pragma once

#include "DataStructures/Box.h"

#include <cstdint>

/**
 * \brief Where the geometry of a mesh is, in the buffers shared by all the meshes.
 */
struct MeshAsset {
    uint32_t BaseVertex{0};
    uint32_t VertexCount{0};
    uint32_t FirstIndex{0};
    uint32_t IndexCount{0};

    /**
     * \brief The box that holds the vertices, in the space of the mesh.
     */
    Box Bounds{};
};
