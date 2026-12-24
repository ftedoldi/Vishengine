#pragma once

#include "Handle.h"
#include "Texture.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

/**
 * \brief What a surface looks like.
 */
struct MaterialAsset {
    /**
     * \brief The texture that is read instead of ColorDiffuse, null for none.
     */
    Handle<Texture> TextureDiffuse{};

    /**
     * \brief The texture that is read instead of ColorSpecular, null for none.
     */
    Handle<Texture> TextureSpecular{};

    /**
     * \brief The texture of the normals, null for none. It is kept, but nothing is drawn with it yet.
     */
    Handle<Texture> TextureNormal{};

    /**
     * \brief The colors are linear, as in a glTF file: how much of the light comes back, from 0 to 1.
     */
    glm::vec4 ColorDiffuse{};
    glm::vec3 ColorSpecular{};

    /**
     * \brief Whether both sides of its triangles are drawn, and lit each from its side: a cloth, a leaf, a sheet.
     *  Otherwise only their front is, which is enough for a closed shape and half the work.
     */
    bool IsTwoSided{false};

    /**
     * \brief Whether TextureDiffuse has holes, so that also the shadows have to read it: see Texture::HasHoles().
     */
    bool HasHoles{false};

    bool operator==(const MaterialAsset&) const = default;
};
