#pragma once

#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>

/**
 * \brief What the shaders of the scene read, with the same layout as there (std430).
 */
namespace VE::Scene {

/**
 * \brief An entity that is drawn.
 */
struct InstanceData {
    /**
     * \brief xyz is its position in the world, w its scale.
     */
    glm::vec4 WorldPositionAndScale{};

    /**
     * \brief Its rotation in the world, a quaternion whose real part is w.
     */
    glm::vec4 WorldRotation{};
    uint32_t DrawableID{};

    /**
     * \brief A bit for each RenderLayer that does not draw it.
     */
    uint32_t HiddenLayers{};
    std::array<uint32_t, 2> Padding{};
};

/**
 * \brief A mesh with a material: it is drawn by one command.
 */
struct DrawableInfo {
    /**
     * \brief The center of the box of the mesh, in the space of the mesh.
     */
    glm::vec4 BoundsCenter{};

    /**
     * \brief Half the size of the box of the mesh, in the space of the mesh.
     */
    glm::vec4 BoundsExtent{};

    /**
     * \brief The place of its command, NoCommand when it has nothing to draw.
     */
    uint32_t CommandIndex{NoCommand};

    /**
     * \brief Where the visible instances of the drawable are listed.
     */
    uint32_t BaseInstance{};

    /**
     * \brief The place of its material, among the ones of the batches.
     */
    uint32_t MaterialIndex{};
    uint32_t Padding{};
};

/**
 * \brief What the shaders read of a material: its textures are bound apart.
 */
struct MaterialData {
    glm::vec4 DiffuseColor{};
    glm::vec3 SpecularColor{};

    /**
     * \brief 1 when the texture is read instead of the color, 0 when there is none.
     */
    uint32_t HasTextureDiffuse{};

    /**
     * \brief 1 when the texture is read instead of the color, 0 when there is none.
     */
    uint32_t HasTextureSpecular{};

    /**
     * \brief What the alpha of the color is multiplied by.
     */
    float Opacity{1.f};

    /**
     * \brief 1 when nothing is drawn where the alpha is less than HoleAlpha, 0 when its alpha does not count.
     */
    uint32_t HasHoles{};
    uint32_t Padding{};
};

/**
 * \brief The five integers of an indexed indirect draw: see GpuCommands::DrawIndexedIndirect().
 */
struct DrawCommand {
    uint32_t IndexCount{};
    uint32_t InstanceCount{};
    uint32_t FirstIndex{};
    int32_t BaseVertex{};
    uint32_t BaseInstance{};
};

static_assert(sizeof(InstanceData) == 48 && alignof(InstanceData) == 4, "InstanceData must match its std430 layout in the shaders");
static_assert(sizeof(DrawableInfo) == 48 && alignof(DrawableInfo) == 4, "DrawableInfo must match its std430 layout in the shaders");
static_assert(sizeof(MaterialData) == 48 && alignof(MaterialData) == 4, "MaterialData must match its std430 layout in the shaders");
static_assert(sizeof(DrawCommand) == 20, "DrawCommand must be the five integers of an indexed indirect draw");

}
