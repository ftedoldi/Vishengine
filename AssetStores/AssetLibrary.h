#pragma once

#include "Platform/Gpu/GpuDevice.h"

#include "MaterialStore.h"
#include "MeshStore.h"
#include "TextureStore.h"

#include <entt/entt.hpp>

// Everything the scene is drawn with. It needs the device as long as it exists.
struct AssetLibrary {
    AssetLibrary(entt::registry& registry, GpuDevice& device);

    TextureStore Textures;
    MaterialStore Materials;
    MeshStore Meshes;
};
