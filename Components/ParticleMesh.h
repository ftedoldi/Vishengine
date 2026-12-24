#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "DataStructures/Box.h"

/**
 * \brief The mesh that draws a cloth or a rope, whose vertices go where its particles are. The mesh belongs to the mesh
 *  entity of the node, as any other: this only says which one it is.
 */
struct ParticleMesh {
    Handle<MeshAsset> Shape{};

    /**
     * \brief The box that held the vertices of an object simulated on the GPU some frames ago, in the space of the
     *  entity. The mesh has a larger one, because this one is late.
     */
    Box ReadBounds{};
};
