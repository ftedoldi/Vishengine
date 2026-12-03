#pragma once

#include "Components/Physics/Cloth.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <vector>

class MaterialStore;
class MeshStore;

// Draws the cloths. It makes each a mesh node, with a grid of triangles that has a vertex for each particle and a two-sided material,
// and at every frame moves the vertices where ClothShapes says the particles are, with the normals of the surface they make. The
// vertices are sent from the CPU: they will stay on the GPU when the physics runs there.
// After PhysicsSystem, which writes ClothShapes. Before TransformSystem, which places a new mesh with its node in the same frame: so
// it reads where the entities are with TransformUtils::ComputeWorldTransform().
// A cloth on an entity that already has meshes is not drawn: a node has its meshes from a single place.
// A class for the stores it is given, and for its scratch memory.
// reads: Cloth, ClothShapes (resource)
// writes: ClothMesh, MeshNode, MeshOwner, Mesh, Material, WorldTransform, BoundingBox, RelativeTransform, TransformDirtyFlag,
//         Relationship
class ClothMeshSystem {
public:
    ClothMeshSystem(MeshStore& meshes, MaterialStore& materials);

    void Update(entt::registry& registry);

private:
    void _makeMesh(entt::registry& registry, entt::entity entity, const Cloth& cloth);

    MeshStore& _meshes;

    MaterialStore& _materials;

    // Scratch memory, kept from frame to frame: the vertices of the cloth being moved, in the space of its entity.
    std::vector<glm::vec3> _vertices{};

    std::vector<glm::vec3> _normals{};
};
