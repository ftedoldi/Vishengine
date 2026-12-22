#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"

/**
 * \brief What the mesh of an entity looks like. Change it with registry.replace() or patch(): writing into it is not
 *  noticed.
 */
struct Material {
    Handle<MaterialAsset> Value{};
};
