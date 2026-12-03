#pragma once

#include "AssetHolder.h"
#include "ComponentReferences.h"
#include "Components/Mesh.h"
#include "DataStructures/RangeAllocator.h"
#include "MeshAsset.h"
#include "SlotMap.h"

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

#include <entt/entt.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// CPU-side geometry, only used to create a mesh: it is not kept once uploaded to the GPU.
struct RawMeshData {
    std::vector<glm::vec3> Vertices{};
    std::vector<uint32_t> Indices{};
    std::vector<glm::vec2> TextureCoords{};
    std::vector<glm::vec3> Normals{};
};

// Owns the geometry of the meshes, on the GPU. A mesh is released with the last Mesh component or HeldMesh that refers to it; one that
// has never been used stays.
// All the meshes live in the same buffers, so that a single (indirect) draw call can draw many of them.
class MeshStore {
public:
    explicit MeshStore(entt::registry& registry);

    ~MeshStore();

    MeshStore(const MeshStore&) = delete;
    MeshStore& operator=(const MeshStore&) = delete;
    MeshStore(MeshStore&&) = delete;
    MeshStore& operator=(MeshStore&&) = delete;

    Handle<MeshAsset> Add(RawMeshData&& rawMeshData);

    // Moves the vertices of a mesh, which must exist: as many positions and normals as it has vertices. Its triangles and its texture
    // coordinates stay. For a mesh that changes shape, e.g. a cloth: sent from the CPU at every change.
    void Update(Handle<MeshAsset> handle, std::span<const glm::vec3> vertices, std::span<const glm::vec3> normals);

    // For who moves the vertices of a mesh on the GPU, without bringing them to the CPU: the names of the OpenGL buffers with the
    // positions and the normals of all the meshes, three floats for each vertex, where the ones of a mesh start at its BaseVertex.
    // They change when a mesh is added: ask again at every frame. Who writes there says where the vertices are now with SetBounds().
    [[nodiscard]] uint32_t GetPositionBuffer() const { return _positionBuffer; }

    [[nodiscard]] uint32_t GetNormalBuffer() const { return _normalBuffer; }

    // The box that holds the vertices of a mesh, which must exist, when they were moved on the GPU.
    void SetBounds(Handle<MeshAsset> handle, const Box& bounds);

    // Another number whenever the bounds of a mesh change (see Update, SetBounds): for what keeps a copy of them, as GpuScene.
    [[nodiscard]] uint32_t GetBoundsVersion() const { return _boundsVersion; }

    // Null if it has been released. Valid until a mesh is added.
    [[nodiscard]] const MeshAsset* Get(const Handle<MeshAsset> handle) const { return _meshes.Get(handle); }

    [[nodiscard]] std::size_t GetCount() const { return _meshes.GetCount(); }

    // Called for the Mesh components, and by HeldMesh.
    void AddReference(const Handle<MeshAsset> handle) { _meshes.AddReference(handle); }

    void Release(Handle<MeshAsset> handle);

    // The vertex array with the buffers of all the meshes (0 until the first mesh is created).
    // Attributes: 0 position, 1 texture coordinates, 2 normal.
    [[nodiscard]] uint32_t GetVertexArray() const { return _vertexArray; }

    // Reads the geometry of a mesh, that must exist, back from the GPU. Slow: it waits for the GPU.
    [[nodiscard]] RawMeshData Read(Handle<MeshAsset> handle) const;

    [[nodiscard]] const RangeAllocator& GetVertexRanges() const { return _vertexRanges; }

    [[nodiscard]] const RangeAllocator& GetIndexRanges() const { return _indexRanges; }

private:
    // Allocate a range, growing the buffers when there is no space left.
    [[nodiscard]] uint32_t _allocateVertices(uint32_t count);

    [[nodiscard]] uint32_t _allocateIndices(uint32_t count);

    void _createVertexArray();

    SlotMap<MeshAsset> _meshes{};

    uint32_t _vertexArray{0};

    uint32_t _positionBuffer{0};

    uint32_t _textureCoordBuffer{0};

    uint32_t _normalBuffer{0};

    uint32_t _indexBuffer{0};

    RangeAllocator _vertexRanges{};

    RangeAllocator _indexRanges{};

    uint32_t _boundsVersion{0};

    // Last: it uses the store.
    ComponentReferences<Mesh, MeshStore> _references;
};

// Keeps a mesh alive, see AssetHolder.
using HeldMesh = AssetHolder<MeshStore, MeshAsset>;
