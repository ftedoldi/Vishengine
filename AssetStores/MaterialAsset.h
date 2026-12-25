#pragma once

#include "Handle.h"
#include "Texture.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>

/**
 * \brief How the alpha of a material is read, as in a glTF file. It says how and when a surface is drawn: in this order.
 */
enum class AlphaMode : uint8_t {
    /**
     * \brief The alpha does not count: it hides everything.
     */
    Opaque,

    /**
     * \brief Nothing is drawn where the alpha is less than VE::Scene::AlphaCutoff. The rest hides everything.
     */
    Mask,

    /**
     * \brief What is behind is seen through it, as much as the alpha says.
     */
    Blend,
};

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
     * \brief Whether nothing is drawn where the alpha is nearly 0, as around the leaves of a branch: see
     *  Texture::GetAlpha(). The shadows have to read the texture too.
     */
    bool IsMasked{false};

    /**
     * \brief Whether what is behind is seen through it, as much as the alpha of its color says. It is drawn after the rest,
     *  casts no shadow, and costs more.
     */
    bool IsBlended{false};

    /**
     * \brief What the alpha is multiplied by when it is blended, from 0 to 1.
     */
    float Opacity{1.f};

    /**
     * \brief Tells how the alpha of this material is read.
     * \return The mode. One that is both masked and blended is blended.
     */
    [[nodiscard]] constexpr AlphaMode GetAlphaMode() const;

    bool operator==(const MaterialAsset&) const = default;
};

constexpr AlphaMode MaterialAsset::GetAlphaMode() const {
    if (IsBlended) {
        return AlphaMode::Blend;
    }
    return IsMasked ? AlphaMode::Mask : AlphaMode::Opaque;
}
