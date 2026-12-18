#include "AssetLibrary.h"

AssetLibrary::AssetLibrary(entt::registry& registry, GpuDevice& device) : Textures{device}, Materials{registry, Textures}, Meshes{registry, device} {}
