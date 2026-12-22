#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>

/// @brief What the shaders of the scene read, with the same layout as there (std430): SceneData, SceneMaterials and CullInstances.glsl.
namespace VE::Scene {

/// @brief The command of a drawable that has nothing to draw.
constexpr uint32_t NoCommand{0xFFFFFFFF};

struct InstanceData {
    glm::vec4 WorldPositionAndScale{};
    glm::vec4 WorldRotation{};
    uint32_t DrawableID{};
    std::array<uint32_t, 3> Padding{};
};

/// @brief A mesh with a material: it is drawn by one command.
struct DrawableInfo {
    /// @brief The bounds of the mesh, in its own space.
    glm::vec4 BoundsCenter{};
    glm::vec4 BoundsExtent{};
    uint32_t CommandIndex{NoCommand};
    /// @brief Where the visible instances of the drawable are listed.
    uint32_t BaseInstance{};
    /// @brief The place of its batch among the materials.
    uint32_t MaterialIndex{};
    uint32_t Padding{};
};

/// @brief What the shaders read of a material: its textures are bound apart.
struct MaterialData {
    glm::vec4 DiffuseColor{};
    glm::vec3 SpecularColor{};
    uint32_t HasTextureDiffuse{};
    uint32_t HasTextureSpecular{};
    std::array<uint32_t, 3> Padding{};
};

/// @brief The five integers of an indexed indirect draw: see GpuCommands::DrawIndexedIndirect().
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
