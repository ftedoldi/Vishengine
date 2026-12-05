#pragma once

#include "AssetStores/Handle.h"
#include "Components/Physics/Cloth.h"
#include "RenderingComponents/ClothVertexWriter.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

class MaterialStore;
class MeshStore;
struct ClothShapes;
struct MeshAsset;

// Draws the cloths. It makes each a mesh node, with a grid of triangles that has a vertex for each particle and a two-sided material,
// and at every frame moves the vertices where ClothShapes says the particles are, with the normals of the surface they make. The
// vertices of a cloth whose particles are on the CPU are sent from there. The ones of a cloth whose particles are in buffers of the
// GPU are written there (ClothVertexWriter), and only the box that holds them comes back, a frame late: the mesh and the entity get
// it enlarged by how much it changed since the frame before.
// After PhysicsSystem, which writes ClothShapes. Before TransformSystem, which places a new mesh with its node in the same frame: so
// it reads where the entities are with TransformUtils::ComputeWorldTransform().
// A cloth on an entity that already has meshes is not drawn: a node has its meshes from a single place.
// The mesh of a cloth goes when its Cloth does, and is made again when the physics makes the cloth again with other squares.
// A class for the stores it is given, for who writes the vertices on the GPU, and for its scratch memory.
// reads: Cloth, ClothShapes (resource)
// writes: ClothMesh, MeshNode, MeshOwner, Mesh, Material, WorldTransform, BoundingBox, RelativeTransform, TransformDirtyFlag,
//         Relationship
class ClothMeshSystem {
public:
    // shadersDirectory: where the compute shader of ClothVertexWriter is.
    ClothMeshSystem(MeshStore& meshes, MaterialStore& materials, const std::filesystem::path& shadersDirectory);

    void Update(entt::registry& registry);

private:
    // The mesh that draws a cloth.
    struct DrawnCloth {
        Handle<MeshAsset> Shape{};
        uint32_t BaseVertex{};
        // How many particles a row has.
        uint32_t Columns{};
    };

    // The mesh of a cloth with this many particles, made now if it has none. Nothing when it is not drawn: the entity is gone, has
    // other meshes, or its description is no longer the one its particles were made from.
    [[nodiscard]] std::optional<DrawnCloth> _findMesh(entt::registry& registry, entt::entity entity, uint32_t particleCount);

    void _makeMesh(entt::registry& registry, entt::entity entity, const Cloth& cloth);

    // Of a cloth that is no longer one, or that was made again with other squares.
    void _removeMesh(entt::registry& registry, entt::entity entity);

    // The cloths whose particles are on the GPU.
    void _moveOnGpu(entt::registry& registry, const ClothShapes& shapes);

    // The boxes of the vertices written on the GPU some frames ago, now that it has made them.
    void _takeBounds(entt::registry& registry);

    MeshStore& _meshes;

    MaterialStore& _materials;

    // Scratch memory, kept from frame to frame: the vertices of the cloth being moved, in the space of its entity.
    std::vector<glm::vec3> _vertices{};

    std::vector<glm::vec3> _normals{};

    ClothVertexWriter _writer;

    // The cloths written on the GPU in this frame, and their entities.
    std::vector<ClothVertexWriter::Cloth> _gpuCloths{};

    std::vector<entt::entity> _gpuEntities{};

    // The entities whose mesh is to be removed, in this frame.
    std::vector<entt::entity> _gone{};
};
