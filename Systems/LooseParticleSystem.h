#pragma once

#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"

#include <entt/entt.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/**
 * \brief Draws the loose particles: lists an instance of a sphere for each. It runs after PhysicsSystem and
 *  PhysicsEffectsSystem, and before who draws them.
 */
// reads: LooseParticles, EffectBody, DrawnParticles (resource), PhysicsEffectsState (resource)
// writes: InstancedMeshes (resource)
class LooseParticleSystem {
public:
    /**
     * \brief Makes the system.
     * \param meshes The store that the spheres are added to. It outlives the system.
     * \param materials The store that the material of the particles is added to. It outlives the system.
     */
    LooseParticleSystem(MeshStore& meshes, MaterialStore& materials);

    /**
     * \brief Lists where the particles are drawn in this frame. The box of their entity stays as it is, around the entity:
     *  each particle can be clicked, and a box around them all would hide what is among them from a click.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

private:
    // The sphere for each of so many particles: the more they are, the fewer triangles it has. Made when it is first needed.
    [[nodiscard]] Handle<MeshAsset> _findSphere(uint32_t particleCount);

    MeshStore& _meshes;

    HeldMaterial _material;

    // From the finest, of radius 1. Empty until they are needed.
    std::array<HeldMesh, 3> _spheres{};
};
