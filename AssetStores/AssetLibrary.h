#pragma once

#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "TextureStore.h"

#include <entt/entt.hpp>

// Everything the scene is drawn with. It needs an OpenGL context as long as it exists.
struct AssetLibrary {
    explicit AssetLibrary(entt::registry& registry) : Meshes{registry} {}

    TextureStore Textures{};
    MaterialController Materials{};
    MeshController Meshes;
};
