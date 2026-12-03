#pragma once

#include "AssetStores/Handle.h"

struct MeshAsset;

// The mesh that draws a cloth, with a vertex for each of its particles: added by ClothMeshSystem, which makes the mesh and moves its
// vertices at every frame. The mesh belongs to the mesh entity of the node, as any other: this only says which one it is.
struct ClothMesh {
    Handle<MeshAsset> Shape{};
};
