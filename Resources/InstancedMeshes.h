#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshAsset.h"
#include "Platform/Gpu/GpuBuffer.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief A mesh that is drawn many times for one entity: its instances are all as large, and none of them is turned.
 */
struct InstancedMesh {
    /**
     * \brief The entity that is selected when an instance is clicked. Its HiddenInLayers hides them all.
     */
    entt::entity Owner{entt::null};

    Handle<MeshAsset> Mesh{};
    Handle<MaterialAsset> Material{};

    /**
     * \brief How large each instance is, as the scale of a transform.
     */
    float Scale{1.f};

    /**
     * \brief The index of the position of the first instance among all of them. The others follow.
     */
    uint32_t First{};

    uint32_t Count{};
};

/**
 * \brief The positions of instances that only the GPU knows.
 */
struct GpuInstancePositions {
    /**
     * \brief A vec4 for each instance, of which xyz is where it is, relative to Origin. Null when there are none.
     */
    const GpuBuffer* Positions{nullptr};

    /**
     * \brief A vec4 for each instance, of which xyz is where it was, relative to Origin.
     */
    const GpuBuffer* PreviousPositions{nullptr};

    /**
     * \brief How far from where it was to where it is each instance is drawn, from 0 to 1.
     */
    float Alpha{1.f};

    /**
     * \brief Where the origin of the positions is, in the world.
     */
    glm::vec3 Origin{0.f};
};

/**
 * \brief The meshes that are drawn many times in this frame without an entity for each: written anew at every update by
 *  LooseParticleSystem.
 */
struct InstancedMeshes {
    /**
     * \brief The ones whose positions are in Positions.
     */
    std::vector<InstancedMesh> Meshes{};

    /**
     * \brief Where the instances are, in the world. Valid until the next update of the physics.
     */
    std::span<const glm::vec3> Positions{};

    /**
     * \brief The ones whose positions are in PositionsOnGpu.
     */
    std::vector<InstancedMesh> MeshesOnGpu{};

    GpuInstancePositions PositionsOnGpu{};
};
