#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"

// What the mesh of the entity looks like. Changed with registry.replace() or patch(). See MaterialStore.
struct Material {
    Handle<MaterialAsset> Value{};
};
