#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"

/**
 * \brief The mesh that draws a cloth or a rope, whose vertices go where its particles are. The mesh belongs to the mesh
 *  entity of the node, as any other: this only says which one it is.
 */
struct ParticleMesh {
    Handle<MeshAsset> Mesh{};
};
