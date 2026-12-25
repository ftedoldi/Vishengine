#include "MeshStore.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <span>

namespace {

constexpr uint32_t InitialVertexCapacity{1u << 16};
constexpr uint32_t InitialIndexCapacity{1u << 18};
constexpr uint32_t InitialBoundsCapacity{1u << 10};

uint32_t GetGrownCapacity(const uint32_t capacity, const uint32_t initialCapacity, const uint32_t neededSize) {
    return std::max({initialCapacity, capacity * 2, capacity + neededSize});
}

// The positions and the normals are also written by a compute shader that moves cloths.
constexpr GpuBufferUsage Written{GpuBufferUsage::Vertex | GpuBufferUsage::Storage};

}

MeshStore::MeshStore(entt::registry& registry, GpuDevice& device)
    : _positionBuffer{device, Written},
      _textureCoordBuffer{device, GpuBufferUsage::Vertex},
      _normalBuffer{device, Written},
      _indexBuffer{device, GpuBufferUsage::Index},
      _boundsBuffer{device, GpuBufferUsage::Storage},
      _references{registry, *this} {}

#pragma region Meshes

Handle<MeshAsset> MeshStore::Add(RawMeshData&& rawMeshData) {
    const auto& vertices{rawMeshData.Vertices};
    const auto& textureCoords{rawMeshData.TextureCoords};
    const auto& indices{rawMeshData.Indices};
    const auto& normals{rawMeshData.Normals};

    assert(!vertices.empty() && !indices.empty());
    assert(textureCoords.size() == vertices.size());
    assert(normals.size() == vertices.size());

    MeshAsset mesh{};
    mesh.VertexCount = static_cast<uint32_t>(vertices.size());
    mesh.IndexCount = static_cast<uint32_t>(indices.size());
    mesh.Bounds = Box{vertices};
    mesh.BaseVertex = _allocateVertices(mesh.VertexCount);
    mesh.FirstIndex = _allocateIndices(mesh.IndexCount);

    _positionBuffer.Update(mesh.BaseVertex, vertices);
    _textureCoordBuffer.Update(mesh.BaseVertex, textureCoords);
    _normalBuffer.Update(mesh.BaseVertex, normals);
    _indexBuffer.Update(mesh.FirstIndex, indices);

    const auto handle{_meshes.Add(mesh)};
    _writeBounds(handle, mesh.Bounds);
    return handle;
}

void MeshStore::Update(const Handle<MeshAsset> handle, const std::span<const glm::vec3> vertices, const std::span<const glm::vec3> normals) {
    auto* const mesh{_meshes.Get(handle)};
    assert(mesh && vertices.size() == mesh->VertexCount && normals.size() == mesh->VertexCount);
    _positionBuffer.Update(mesh->BaseVertex, vertices);
    _normalBuffer.Update(mesh->BaseVertex, normals);
    mesh->Bounds = Box{vertices};
    _writeBounds(handle, mesh->Bounds);
}

RawMeshData MeshStore::Read(const Handle<MeshAsset> handle) const {
    assert(_meshes.Get(handle));
    const auto& mesh{*_meshes.Get(handle)};
    RawMeshData rawMeshData{};
    rawMeshData.Vertices.resize(mesh.VertexCount);
    rawMeshData.TextureCoords.resize(mesh.VertexCount);
    rawMeshData.Normals.resize(mesh.VertexCount);
    rawMeshData.Indices.resize(mesh.IndexCount);
    _positionBuffer.Read(mesh.BaseVertex, rawMeshData.Vertices);
    _textureCoordBuffer.Read(mesh.BaseVertex, rawMeshData.TextureCoords);
    _normalBuffer.Read(mesh.BaseVertex, rawMeshData.Normals);
    _indexBuffer.Read(mesh.FirstIndex, rawMeshData.Indices);
    return rawMeshData;
}

#pragma endregion

#pragma region Getters

const MeshAsset* MeshStore::Get(const Handle<MeshAsset> handle) const {
    return _meshes.Get(handle);
}

std::size_t MeshStore::GetCount() const {
    return _meshes.GetCount();
}

const GpuBuffer& MeshStore::GetPositionBuffer() const {
    return _positionBuffer;
}

const GpuBuffer& MeshStore::GetTextureCoordBuffer() const {
    return _textureCoordBuffer;
}

const GpuBuffer& MeshStore::GetNormalBuffer() const {
    return _normalBuffer;
}

const GpuBuffer& MeshStore::GetIndexBuffer() const {
    return _indexBuffer;
}

const GpuBuffer& MeshStore::GetBoundsBuffer() const {
    return _boundsBuffer;
}

const RangeAllocator& MeshStore::GetVertexRanges() const {
    return _vertexRanges;
}

const RangeAllocator& MeshStore::GetIndexRanges() const {
    return _indexRanges;
}

#pragma endregion

#pragma region References

void MeshStore::AddReference(const Handle<MeshAsset> handle) {
    _meshes.AddReference(handle);
}

void MeshStore::Release(const Handle<MeshAsset> handle) {
    if (_meshes.RemoveReference(handle)) {
        const auto& mesh{*_meshes.Get(handle)};
        _vertexRanges.Free(mesh.BaseVertex, mesh.VertexCount);
        _indexRanges.Free(mesh.FirstIndex, mesh.IndexCount);
        _meshes.Remove(handle);
    }
}

#pragma endregion

uint32_t MeshStore::_allocateVertices(const uint32_t count) {
    if (const auto offset{_vertexRanges.Allocate(count)}) {
        return *offset;
    }

    const uint32_t capacity{GetGrownCapacity(_vertexRanges.GetCapacity(), InitialVertexCapacity, count)};
    _positionBuffer.Grow(capacity * sizeof(glm::vec3));
    _textureCoordBuffer.Grow(capacity * sizeof(glm::vec2));
    _normalBuffer.Grow(capacity * sizeof(glm::vec3));
    _vertexRanges.Grow(capacity);
    return *_vertexRanges.Allocate(count);
}

uint32_t MeshStore::_allocateIndices(const uint32_t count) {
    if (const auto offset{_indexRanges.Allocate(count)}) {
        return *offset;
    }

    const uint32_t capacity{GetGrownCapacity(_indexRanges.GetCapacity(), InitialIndexCapacity, count)};
    _indexBuffer.Grow(capacity * sizeof(uint32_t));
    _indexRanges.Grow(capacity);
    return *_indexRanges.Allocate(count);
}

void MeshStore::_writeBounds(const Handle<MeshAsset> handle, const Box& bounds) {
    const auto capacity{static_cast<uint32_t>(_boundsBuffer.GetBytes() / sizeof(VE::Mesh::BoundsData))};
    if (handle.Index >= capacity) {
        _boundsBuffer.Grow(GetGrownCapacity(capacity, InitialBoundsCapacity, handle.Index + 1 - capacity) * sizeof(VE::Mesh::BoundsData));
    }
    _boundsBuffer.Update(handle.Index, std::array{VE::Mesh::BoundsData{.Min = glm::vec4{bounds.Min, 0.f}, .Max = glm::vec4{bounds.Max, 0.f}}});
}
