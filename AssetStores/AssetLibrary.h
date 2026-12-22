#pragma once

#include "Platform/Gpu/GpuDevice.h"

#include "MaterialStore.h"
#include "MeshStore.h"
#include "TextureStore.h"

#include <entt/entt.hpp>

/**
 * \brief Everything that the scene is drawn with.
 */
struct AssetLibrary {
    /**
     * \brief Makes the stores, with nothing in them.
     * \param registry The registry of the scene. It outlives the stores.
     * \param device The GPU device. It outlives the stores.
     */
    AssetLibrary(entt::registry& registry, GpuDevice& device);

    TextureStore Textures;
    MaterialStore Materials;
    MeshStore Meshes;
};
