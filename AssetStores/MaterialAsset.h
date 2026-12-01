#pragma once

#include "Handle.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

class Texture;

// How a surface looks like.
struct MaterialAsset {
    // Null without a texture.
    Handle<Texture> TextureDiffuse{};
    Handle<Texture> TextureSpecular{};
    Handle<Texture> TextureNormal{};
    glm::vec4 ColorDiffuse{};
    glm::vec3 ColorSpecular{};

    bool operator==(const MaterialAsset&) const = default;
};
