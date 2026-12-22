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

/**
 * \brief The buffers of the vertices, by the number that a draw binds them at: positions, texture coordinates,
 *  normals.
 */
constexpr std::array VertexFormats{GpuVertexFormat::Float3, GpuVertexFormat::Float2, GpuVertexFormat::Float3};

}

/**
 * \brief The geometry of a mesh on the CPU: only to make a mesh or to read one back, it is not kept.
 */
struct RawMeshData {
    std::vector<glm::vec3> Vertices{};

    /**
     * \brief The three vertices of each triangle, counterclockwise when it is seen from its front.
     */
    std::vector<uint32_t> Indices{};
    std::vector<glm::vec2> TextureCoords{};
    std::vector<glm::vec3> Normals{};
};

/**
 * \brief Owns the geometry of the meshes, all in the same buffers of the GPU. A mesh is released with the last Mesh
 *  component or HeldMesh that refers to it. One that has never been used stays.
 */
class MeshStore {
public:
    /**
     * \brief Makes a store without meshes.
     * \param registry The registry of the scene. It outlives the store.
     * \param device The GPU device. It outlives the store.
     */
    MeshStore(entt::registry& registry, GpuDevice& device);

    MeshStore(const MeshStore&) = delete("the registry refers to it");

    MeshStore& operator=(const MeshStore&) = delete("the registry refers to it");

    MeshStore(MeshStore&&) = delete("the registry refers to it");

    MeshStore& operator=(MeshStore&&) = delete("the registry refers to it");

#pragma region Meshes

    /**
     * \brief Adds a mesh.
     * \param rawMeshData The geometry of the mesh: not empty, with a texture coordinate and a normal for each vertex.
     * \return The handle to the mesh.
     */
    Handle<MeshAsset> Add(RawMeshData&& rawMeshData);

    /**
     * \brief Moves the vertices of a mesh that changes shape, such as a cloth. Its triangles and its texture
     *  coordinates stay.
     * \param handle The handle to the mesh, which exists.
     * \param vertices The new positions, as many as the mesh has vertices.
     * \param normals The new normals, as many as the mesh has vertices.
     */
    void Update(Handle<MeshAsset> handle, std::span<const glm::vec3> vertices, std::span<const glm::vec3> normals);

    /**
     * \brief Reads the geometry of a mesh back from the GPU, and waits for it.
     * \param handle The handle to the mesh, which exists.
     * \return The geometry of the mesh.
     */
    [[nodiscard]] RawMeshData Read(Handle<MeshAsset> handle) const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Finds a mesh.
     * \param handle The handle to the mesh.
     * \return The mesh, null if it has been released. Valid until a mesh is added.
     */
    [[nodiscard]] const MeshAsset* Get(Handle<MeshAsset> handle) const;

    /**
     * \brief Tells how many meshes there are.
     * \return The number of meshes.
     */
    [[nodiscard]] std::size_t GetCount() const;

    /**
     * \brief Gives the positions of the vertices of all the meshes. Whoever moves them on the GPU then calls
     *  SetBounds().
     * \return The buffer, as VE::Mesh::VertexFormats says: a mesh starts at its BaseVertex. Without storage until a
     *  mesh is added.
     */
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    /**
     * \brief Gives the texture coordinates of the vertices of all the meshes.
     * \return The buffer, as VE::Mesh::VertexFormats says: a mesh starts at its BaseVertex. Without storage until a
     *  mesh is added.
     */
    [[nodiscard]] const GpuBuffer& GetTextureCoordBuffer() const;

    /**
     * \brief Gives the normals of the vertices of all the meshes.
     * \return The buffer, as VE::Mesh::VertexFormats says: a mesh starts at its BaseVertex. Without storage until a
     *  mesh is added.
     */
    [[nodiscard]] const GpuBuffer& GetNormalBuffer() const;

    /**
     * \brief Gives the indices of the triangles of all the meshes, counted from the BaseVertex of each.
     * \return The buffer, of 32 bits for each index: a mesh starts at its FirstIndex. Without storage until a mesh is
     *  added.
     */
    [[nodiscard]] const GpuBuffer& GetIndexBuffer() const;

    /**
     * \brief Tells whoever keeps a copy of the bounds of the meshes when to copy them again.
     * \return Another number whenever the bounds of a mesh change.
     */
    [[nodiscard]] uint32_t GetBoundsVersion() const;

    /**
     * \brief Tells which places of the buffers of the vertices are taken.
     * \return The places, in vertices.
     */
    [[nodiscard]] const RangeAllocator& GetVertexRanges() const;

    /**
     * \brief Tells which places of the buffer of the indices are taken.
     * \return The places, in indices.
     */
    [[nodiscard]] const RangeAllocator& GetIndexRanges() const;

#pragma endregion

    /**
     * \brief Tells the store where the vertices of a mesh are, when they were moved on the GPU.
     * \param handle The handle to the mesh, which exists.
     * \param bounds The box that holds the vertices, in the space of the mesh.
     */
    void SetBounds(Handle<MeshAsset> handle, const Box& bounds);

#pragma region References

    /**
     * \brief Counts one more reference to a mesh. The Mesh components and HeldMesh do it by themselves.
     * \param handle The handle to the mesh. Nothing happens if it has been released.
     */
    void AddReference(Handle<MeshAsset> handle);

    /**
     * \brief Counts one less reference to a mesh, which goes with the last one.
     * \param handle The handle to the mesh, given to AddReference() before. Nothing happens if it has been released.
     */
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

/**
 * \brief Keeps a mesh alive.
 */
using HeldMesh = AssetHolder<MeshStore, MeshAsset>;
