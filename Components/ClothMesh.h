#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "DataStructures/Box.h"

// The mesh that draws a cloth, with a vertex for each of its particles: added by ClothMeshSystem, which makes the mesh and moves its
// vertices at every frame. The mesh belongs to the mesh entity of the node, as any other: this only says which one it is.
struct ClothMesh {
    Handle<MeshAsset> Shape{};

    // Of a cloth whose vertices are moved on the GPU: the box that held them when it was last read from there. The box the mesh is
    // given is larger, by how much this one changed since the time before: it is read late.
    Box ReadBounds{};
};
