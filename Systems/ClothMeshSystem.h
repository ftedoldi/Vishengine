#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/MeshStore.h"
#include "Components/Physics/Cloth.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/ClothVertexWriter.h"
#include "Resources/PhysicsEffectsState.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

/**
 * \brief Draws the cloths: gives each a mesh that goes where its particles are, and takes it away when it is no longer
 *  a cloth. It runs after PhysicsSystem and PhysicsEffectsSystem, and before TransformSystem.
 */
// reads: Cloth, EffectBody, ClothShapes (resource), PhysicsEffectsState (resource)
// writes: ClothMesh, MeshNode, MeshOwner, Mesh, Material, WorldTransform, BoundingBox, RelativeTransform, TransformDirtyFlag,
//         Relationship
class ClothMeshSystem {
public:
    /**
     * \brief Makes the system. Throws when its shader cannot be read or used.
     * \param device The GPU device. It outlives the system.
     * \param meshes The store that the meshes of the cloths are added to. It outlives the system.
     * \param materials The store that the material of the cloths is added to. It outlives the system.
     * \param spirvDirectory The folder of the compiled shaders.
     */
    ClothMeshSystem(GpuDevice& device, MeshStore& meshes, MaterialStore& materials, const std::filesystem::path& spirvDirectory);

    /**
     * \brief Moves the meshes where the particles of the cloths are. A cloth whose entity has other meshes is not
     *  drawn. The box of a cloth that is an effect is some frames late, and larger for it.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

private:
    // Defined in the .cpp, the only one that reads it.
    struct DrawnCloth;

    // The mesh of a cloth with this many particles, made now if it has none. Nothing when it is not drawn: the entity is gone, has
    // other meshes, or its description is no longer the one its particles were made from.
    [[nodiscard]] std::optional<DrawnCloth> _findMesh(entt::registry& registry, entt::entity entity, uint32_t particleCount);

    void _makeMesh(entt::registry& registry, entt::entity entity, const Cloth& cloth);

    // The ones that are effects: their particles are on the GPU, and so are their vertices.
    void _moveEffects(entt::registry& registry, const PhysicsEffectsState& effects);

    // The boxes of the vertices written on the GPU some frames ago, now that it has made them.
    void _takeBounds(entt::registry& registry);

    MeshStore& _meshes;

    MaterialStore& _materials;

    // Scratch memory, kept from frame to frame: the vertices of the cloth being moved, in the space of its entity.
    std::vector<glm::vec3> _vertices{};

    std::vector<glm::vec3> _normals{};

    ClothVertexWriter _writer;

    // The cloths written on the GPU in this frame, and their entities.
    std::vector<ClothToWrite> _effects{};

    std::vector<entt::entity> _effectEntities{};

    // The entities whose mesh is to be removed, in this frame.
    std::vector<entt::entity> _gone{};
};
