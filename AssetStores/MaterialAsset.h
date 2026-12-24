#pragma once

#include "Handle.h"
#include "Texture.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>

/**
 * \brief How much a surface hides of what is behind it, which says how and when it is drawn: in this order.
 */
enum class SurfaceKind : uint8_t {
    /**
     * \brief It hides everything.
     */
    Solid,

    /**
     * \brief It hides everything but where its texture has holes.
     */
    WithHoles,

    /**
     * \brief What is behind is seen through it.
     */
    Blended,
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
    bool HasHoles{false};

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
     * \brief Tells how much of what is behind it a surface of this material hides.
     * \return The kind of surface. One that is blended is, whether it has holes or not.
     */
    [[nodiscard]] constexpr SurfaceKind GetSurfaceKind() const;

    bool operator==(const MaterialAsset&) const = default;
};

constexpr SurfaceKind MaterialAsset::GetSurfaceKind() const {
    if (IsBlended) {
        return SurfaceKind::Blended;
    }
    return HasHoles ? SurfaceKind::WithHoles : SurfaceKind::Solid;
}
