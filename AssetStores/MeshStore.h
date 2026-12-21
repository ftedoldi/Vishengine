#pragma once

#include "AssetHolder.h"
#include "ComponentReferences.h"
#include "Components/Mesh.h"
#include "DataStructures/RangeAllocator.h"
#include "MeshAsset.h"
#include "Platform/GpuBuffer.h"
#include "Platform/GpuPipeline.h"
#include "SlotMap.h"

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

#include <entt/entt.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

class GpuDevice;

namespace VE::Mesh {

// What the buffers of the vertices hold, in the order of the numbers that a draw binds them at: positions, texture coordinates, normals.
constexpr std::array VertexFormats{GpuVertexFormat::Float3, GpuVertexFormat::Float2, GpuVertexFormat::Float3};

}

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
    // The buffers are made on the device, which outlives the store.
    MeshStore(entt::registry& registry, GpuDevice& device);

    MeshStore(const MeshStore&) = delete;

    MeshStore& operator=(const MeshStore&) = delete;

    MeshStore(MeshStore&&) = delete;

    MeshStore& operator=(MeshStore&&) = delete;

#pragma region Meshes

    Handle<MeshAsset> Add(RawMeshData&& rawMeshData);

    // Moves the vertices of a mesh, which must exist: as many positions and normals as it has vertices. Its triangles and its texture
    // coordinates stay. For a mesh that changes shape, e.g. a cloth: sent from the CPU at every change.
    void Update(Handle<MeshAsset> handle, std::span<const glm::vec3> vertices, std::span<const glm::vec3> normals);

    // Reads the geometry of a mesh, that must exist, back from the GPU. Slow: it waits for the GPU.
    [[nodiscard]] RawMeshData Read(Handle<MeshAsset> handle) const;

#pragma endregion

#pragma region Getters

    // Null if it has been released. Valid until a mesh is added.
    [[nodiscard]] const MeshAsset* Get(Handle<MeshAsset> handle) const;

    [[nodiscard]] std::size_t GetCount() const;

    // The buffers with the vertices of all the meshes, where the ones of a mesh start at its BaseVertex: three floats for each position and
    // each normal, two for each texture coordinate, a 32-bit integer for each index (from its FirstIndex). Without storage until the
    // first mesh is added. They change when a mesh is added: ask again at every frame.
    // For who moves the vertices of a mesh on the GPU, without bringing them to the CPU: it writes the positions and the normals, and says
    // where the vertices are now with SetBounds().
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    [[nodiscard]] const GpuBuffer& GetTextureCoordBuffer() const;

    [[nodiscard]] const GpuBuffer& GetNormalBuffer() const;

    [[nodiscard]] const GpuBuffer& GetIndexBuffer() const;

    // Another number whenever the bounds of a mesh change (see Update, SetBounds): for what keeps a copy of them, as GpuScene.
    [[nodiscard]] uint32_t GetBoundsVersion() const;

    [[nodiscard]] const RangeAllocator& GetVertexRanges() const;

    [[nodiscard]] const RangeAllocator& GetIndexRanges() const;

#pragma endregion

    // The box that holds the vertices of a mesh, which must exist, when they were moved on the GPU.
    void SetBounds(Handle<MeshAsset> handle, const Box& bounds);

#pragma region References

    // Called for the Mesh components, and by HeldMesh.
    void AddReference(Handle<MeshAsset> handle);

    void Release(Handle<MeshAsset> handle);

#pragma endregion

private:
    // Allocate a range, growing the buffers when there is no space left.
    [[nodiscard]] uint32_t _allocateVertices(uint32_t count);

    [[nodiscard]] uint32_t _allocateIndices(uint32_t count);

    GpuDevice& _device;

    SlotMap<MeshAsset> _meshes{};

    GpuBuffer _positionBuffer{};

    GpuBuffer _textureCoordBuffer{};

    GpuBuffer _normalBuffer{};

    GpuBuffer _indexBuffer{};

    RangeAllocator _vertexRanges{};

    RangeAllocator _indexRanges{};

    uint32_t _boundsVersion{0};

    // Last: it uses the store.
    ComponentReferences<Mesh, MeshStore> _references;
};

// Keeps a mesh alive, see AssetHolder.
using HeldMesh = AssetHolder<MeshStore, MeshAsset>;
