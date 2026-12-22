#pragma once

#include "Handle.h"
#include "Texture.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

// How a surface looks like.
struct MaterialAsset {
    // Null without a texture.
    Handle<Texture> TextureDiffuse{};
    Handle<Texture> TextureSpecular{};
    Handle<Texture> TextureNormal{};
    glm::vec4 ColorDiffuse{};
    glm::vec3 ColorSpecular{};

    // Whether both sides of its triangles are drawn, and lit each from its side: a cloth, a leaf, a sheet. Otherwise only their front
    // is, which is enough for a closed shape and half the work.
    bool IsTwoSided{false};

    bool operator==(const MaterialAsset&) const = default;
};
