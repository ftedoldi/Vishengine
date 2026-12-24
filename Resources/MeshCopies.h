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
 * \brief Copies of a mesh that belong to an entity: all as large, none of them turned.
 */
struct MeshCopyGroup {
    /**
     * \brief The entity that is selected when a copy is clicked. Its HiddenInLayers hides the copies.
     */
    entt::entity Owner{entt::null};

    Handle<MeshAsset> Shape{};
    Handle<MaterialAsset> Look{};

    /**
     * \brief How large each copy is, as the scale of a transform.
     */
    float Scale{1.f};

    /**
     * \brief Where the place of the first copy is among all the places. The others follow.
     */
    uint32_t First{};

    uint32_t Count{};
};

/**
 * \brief The places of copies that only the GPU knows.
 */
struct GpuCopyPlaces {
    /**
     * \brief A vec4 for each place, of which xyz is where it is, relative to Origin. Null when there are none.
     */
    const GpuBuffer* Positions{nullptr};

    /**
     * \brief A vec4 for each place, of which xyz is where it was, relative to Origin.
     */
    const GpuBuffer* PreviousPositions{nullptr};

    /**
     * \brief How far from where it was to where it is each copy is drawn, from 0 to 1.
     */
    float Alpha{1.f};

    /**
     * \brief Where the origin of the places is, in the world.
     */
    glm::vec3 Origin{0.f};
};

/**
 * \brief The meshes that are drawn many times in this frame without an entity for each: written anew at every update by
 *  LooseParticleSystem.
 */
struct MeshCopies {
    /**
     * \brief The groups whose places are in Places.
     */
    std::vector<MeshCopyGroup> Groups{};

    /**
     * \brief Where the copies are, in the world. Valid until the next update of the physics.
     */
    std::span<const glm::vec3> Places{};

    /**
     * \brief The groups whose places are in PlacesOnGpu.
     */
    std::vector<MeshCopyGroup> GroupsOnGpu{};

    GpuCopyPlaces PlacesOnGpu{};
};
