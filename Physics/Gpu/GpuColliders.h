#pragma once

#include "DataStructures/Plane.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Platform/Gpu/GpuBuffer.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

class GpuDevice;
class TriangleBvh;

// The planes and the solids of a GpuParticleSolver, and where they are in the current substep, on the GPU: one buffer, as
// ParticleColliders.glsl reads it, and the trees of the meshes in two more.
class GpuColliders {
public:
    explicit GpuColliders(GpuDevice& device);

#pragma region Colliders

    void SetPlanes(std::span<const Plane> planes);

    void MovePlane(uint32_t plane, const Plane& target);

    void SetSolids(std::span<const Solid> solids);

    void MoveSolid(uint32_t solid, const Solid& target);

    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    // Sends where they are.
    void BeginStep(float deltaSeconds);

    // Sends where they are, if any moved.
    void Advance(float progress);

    void EndStep();

    // Binds the buffer, and the trees of the meshes when there are any.
    void Bind() const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    [[nodiscard]] std::span<const Solid> GetSolids() const;

#pragma endregion

private:
    void _upload();

    // The sizes of a solid as ParticleColliders.glsl reads them: the ones of its kind, and of a mesh its first node.
    [[nodiscard]] glm::vec4 _packSizes(const Solid& solid);

    // Sends the mesh the first time it is asked for. Returns its first node.
    [[nodiscard]] uint32_t _findMeshRoot(const TriangleBvh& shape);

    GpuDevice& _device;

    MovingPlanes _planes{};

    MovingSolids _solids{};

    GpuBuffer _colliderBuffer;

    // Two vec4 for each node, three for each triangle, numbered across all the meshes. Never removed.
    std::vector<glm::vec4> _meshNodes{};

    std::vector<glm::vec4> _meshVertices{};

    GpuBuffer _meshNodeBuffer;

    GpuBuffer _meshVertexBuffer;

    std::vector<std::pair<const TriangleBvh*, uint32_t>> _meshRoots{};

    // Scratch memory kept from call to call.
    std::vector<glm::vec4> _transfer{};
};
