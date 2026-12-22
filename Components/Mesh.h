#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"

/**
 * \brief The shape of an entity. Several entities can have the same. Change it with registry.replace() or patch():
 *  writing into it is not noticed.
 */
struct Mesh {
    Handle<MeshAsset> Value{};
};
