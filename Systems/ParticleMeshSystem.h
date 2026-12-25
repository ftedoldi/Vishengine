#pragma once

#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/ParticleVertexWriter.h"
#include "Resources/DrawnParticles.h"
#include "Resources/PhysicsEffectsState.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

/**
 * \brief Draws the cloths and the ropes: gives each a mesh that goes where its particles are, and takes it away when it
 *  is no longer one. It runs after PhysicsSystem and PhysicsEffectsSystem, and before TransformSystem.
 */
// reads: Cloth, Rope, EffectBody, DrawnParticles (resource), PhysicsEffectsState (resource)
// writes: ParticleMesh, MeshNode, MeshOwner, Mesh, Material, WorldTransform, BoundingBox, RelativeTransform, TransformDirtyFlag,
//         Relationship
class ParticleMeshSystem {
public:
    /**
     * \brief Makes the system. Throws when its shaders cannot be read or used.
     * \param device The GPU device. It outlives the system.
     * \param meshes The store that the meshes of the objects are added to. It outlives the system.
     * \param materials The store that the materials of the objects are added to. It outlives the system.
     * \param spirvDirectory The folder of the compiled shaders.
     */
    ParticleMeshSystem(GpuDevice& device, MeshStore& meshes, MaterialStore& materials, const std::filesystem::path& spirvDirectory);

    /**
     * \brief Moves the meshes where the particles are. An object whose entity has other meshes is not drawn. The box of
     *  one that is an effect is some frames late, and larger for it.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

private:
    // Defined in the .cpp, the only one that reads it.
    struct DrawnObject;

    // The mesh of an object with this many particles, made now if it has none. Nothing when it is not drawn: its entity has other meshes, or
    // its description is no longer the one its particles were made from.
    template<typename Description>
    [[nodiscard]] std::optional<DrawnObject> _findMesh(entt::registry& registry, entt::entity entity, const Description& description, uint32_t particleCount);

    // Of the simulation: the vertices are written here.
    template<typename Description>
    void _move(entt::registry& registry, const DrawnParticles& drawn, const DrawnParticles::Object& object, const Description& description);

    // Of the effects: their particles are on the GPU, and so are their vertices. EntityView: of a description, with where its particles are.
    template<typename EntityView>
    void _moveEffects(entt::registry& registry, const EntityView& objects, const PhysicsEffectsState& effects, ParticleVertexWriter& writer);

    // The boxes of the vertices written on the GPU some frames ago, now that it has made them.
    void _takeBounds(entt::registry& registry, ParticleVertexWriter& writer);

    MeshStore& _meshes;

    MaterialStore& _materials;

    ParticleVertexWriter _clothWriter;

    ParticleVertexWriter _ropeWriter;

    // Scratch memory, kept from frame to frame: the particles and the vertices of the object being moved, in the space of its entity.
    std::vector<glm::vec3> _particles{};

    std::vector<glm::vec3> _vertices{};

    std::vector<glm::vec3> _normals{};

    // The objects written on the GPU, and their entities.
    std::vector<WrittenObject> _effects{};

    std::vector<entt::entity> _effectEntities{};

    // The entities whose mesh is to be removed, in this frame.
    std::vector<entt::entity> _gone{};
};
