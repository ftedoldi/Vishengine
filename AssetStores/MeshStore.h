#pragma once

#include "AssetHolder.h"
#include "ComponentReferences.h"
#include "Components/Mesh.h"
#include "DataStructures/Box.h"
#include "DataStructures/RangeAllocator.h"
#include "Handle.h"
#include "MeshAsset.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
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

namespace VE::Mesh {

/// @brief The buffers of the vertices, by the number that a draw binds them at: positions, texture coordinates, normals.
constexpr std::array VertexFormats{GpuVertexFormat::Float3, GpuVertexFormat::Float2, GpuVertexFormat::Float3};

}

/// @brief The geometry of a mesh on the CPU: only to make a mesh, it is not kept.
struct RawMeshData {
    std::vector<glm::vec3> Vertices{};
    std::vector<uint32_t> Indices{};
    std::vector<glm::vec2> TextureCoords{};
    std::vector<glm::vec3> Normals{};
};

/// @brief Owns the geometry of the meshes, all in the same buffers of the GPU. A mesh is released with the last Mesh component or HeldMesh
/// that refers to it; one that has never been used stays.
class MeshStore {
public:
    /// @param device It outlives the store.
    MeshStore(entt::registry& registry, GpuDevice& device);

    MeshStore(const MeshStore&) = delete("the registry refers to it");

    MeshStore& operator=(const MeshStore&) = delete("the registry refers to it");

    MeshStore(MeshStore&&) = delete("the registry refers to it");

    MeshStore& operator=(MeshStore&&) = delete("the registry refers to it");

#pragma region Meshes

    Handle<MeshAsset> Add(RawMeshData&& rawMeshData);

    /// @brief Moves the vertices of a mesh that changes shape, e.g. a cloth. Its triangles and its texture coordinates stay.
    /// @pre The mesh exists, and there are as many positions and normals as it has vertices.
    void Update(Handle<MeshAsset> handle, std::span<const glm::vec3> vertices, std::span<const glm::vec3> normals);

    /// @brief The geometry of a mesh, back from the GPU.
    /// @pre The mesh exists.
    /// @note Waits for the GPU.
    [[nodiscard]] RawMeshData Read(Handle<MeshAsset> handle) const;

#pragma endregion

#pragma region Getters

    /// @return Null if it has been released. Valid until a mesh is added.
    [[nodiscard]] const MeshAsset* Get(Handle<MeshAsset> handle) const;

    [[nodiscard]] std::size_t GetCount() const;

    /// @brief Of all the meshes, as VE::Mesh::VertexFormats says: a mesh starts at its BaseVertex. Without storage until a mesh is added, as
    /// the other buffers. When the vertices are moved on the GPU, SetBounds() says where they are.
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    [[nodiscard]] const GpuBuffer& GetTextureCoordBuffer() const;

    [[nodiscard]] const GpuBuffer& GetNormalBuffer() const;

    /// @brief Of 32 bits: a mesh starts at its FirstIndex.
    [[nodiscard]] const GpuBuffer& GetIndexBuffer() const;

    /// @brief Another number whenever the bounds of a mesh change: for what keeps a copy of them.
    [[nodiscard]] uint32_t GetBoundsVersion() const;

    [[nodiscard]] const RangeAllocator& GetVertexRanges() const;

    [[nodiscard]] const RangeAllocator& GetIndexRanges() const;

#pragma endregion

    /// @brief The box that holds the vertices of a mesh, when they were moved on the GPU.
    /// @pre The mesh exists.
    void SetBounds(Handle<MeshAsset> handle, const Box& bounds);

#pragma region References

    /// @brief Called for the Mesh components, and by HeldMesh.
    void AddReference(Handle<MeshAsset> handle);

    void Release(Handle<MeshAsset> handle);

#pragma endregion

private:
    // Allocate a range, growing the buffers when there is no space left.
    [[nodiscard]] uint32_t _allocateVertices(uint32_t count);

    [[nodiscard]] uint32_t _allocateIndices(uint32_t count);

    SlotMap<MeshAsset> _meshes{};

    GpuBuffer _positionBuffer;

    GpuBuffer _textureCoordBuffer;

    GpuBuffer _normalBuffer;

    GpuBuffer _indexBuffer;

    RangeAllocator _vertexRanges{};

    RangeAllocator _indexRanges{};

    uint32_t _boundsVersion{0};

    // Last: it uses the store.
    ComponentReferences<Mesh, MeshStore> _references;
};

/// @brief Keeps a mesh alive: see AssetHolder.
using HeldMesh = AssetHolder<MeshStore, MeshAsset>;
