#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"

// The shape of the entity: several entities can have the same. Changed with registry.replace() or patch(). See MeshStore.
struct Mesh {
    Handle<MeshAsset> Value{};
};
