#pragma once

#include "Controllers/MeshController.h"
#include "MaterialStore.h"
#include "TextureStore.h"

#include <entt/entt.hpp>

// Everything the scene is drawn with. It needs an OpenGL context as long as it exists.
struct AssetLibrary {
    explicit AssetLibrary(entt::registry& registry) : Materials{registry, Textures}, Meshes{registry} {}

    TextureStore Textures{};
    MaterialStore Materials;
    MeshController Meshes;
};
