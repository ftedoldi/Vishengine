#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "DataStructures/Box.h"

/**
 * \brief The mesh that draws a cloth, with a vertex for each of its particles. The mesh belongs to the mesh entity of
 *  the node, as any other: this only says which one it is.
 */
struct ClothMesh {
    Handle<MeshAsset> Shape{};

    /**
     * \brief The box that held the vertices of a cloth simulated on the GPU some frames ago, in the space of the
     *  entity. The mesh has a larger one, because this one is late.
     */
    Box ReadBounds{};
};
