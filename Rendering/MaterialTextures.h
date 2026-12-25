#pragma once

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/TextureStore.h"
#include "Platform/Gpu/GpuCommands.h"

/**
 * \brief The textures of a material, for the shaders that draw with it. One that the material does not have stays as it is:
 *  the shaders know which ones it has.
 */
namespace VE::MaterialTextures {

/**
 * \brief Makes the next draws read the diffuse texture of a material, which is all that a shader needs to find what it
 *  cuts out.
 * \param commands The commands to add to.
 * \param material The material.
 * \param textures The store of the textures.
 */
void BindDiffuse(GpuCommands& commands, const MaterialAsset& material, const TextureStore& textures);

/**
 * \brief Makes the next draws read every texture of a material that something is drawn with.
 * \param commands The commands to add to.
 * \param material The material.
 * \param textures The store of the textures.
 */
void BindAll(GpuCommands& commands, const MaterialAsset& material, const TextureStore& textures);

}
