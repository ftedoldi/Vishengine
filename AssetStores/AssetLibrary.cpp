#include "AssetLibrary.h"

AssetLibrary::AssetLibrary(entt::registry& registry) : Materials{registry, Textures}, Meshes{registry} {}
