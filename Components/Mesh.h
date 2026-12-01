#pragma once

#include "AssetStores/Handle.h"

struct MeshAsset;

// The shape of the entity: several entities can have the same. Changed with registry.replace() or patch(). See MeshStore.
struct Mesh {
    Handle<MeshAsset> Value{};
};
