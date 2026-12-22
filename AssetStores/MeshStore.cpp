#include "MeshStore.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <span>

namespace {

constexpr uint32_t InitialVertexCapacity{1u << 16};
constexpr uint32_t InitialIndexCapacity{1u << 18};

// A larger buffer with the same contents.
[[nodiscard]] GpuBuffer GrowBuffer(GpuDevice& device, const GpuBuffer& buffer, const GpuBufferUsage usage, const std::size_t oldSizeBytes, const std::size_t newSizeBytes) {
    GpuBuffer newBuffer{device, usage, newSizeBytes};
    if (buffer.HasStorage()) {
        device.GetCommands().Copy(buffer, 0, newBuffer, 0, oldSizeBytes);
    }
    return newBuffer;
}

uint32_t GetGrownCapacity(const uint32_t capacity, const uint32_t initialCapacity, const uint32_t neededSize) {
    return std::max({initialCapacity, capacity * 2, capacity + neededSize});
}

// Elements: a vector, a span, an array.
template<std::ranges::contiguous_range Elements>
    requires std::ranges::sized_range<Elements>
void Upload(const GpuBuffer& buffer, const uint32_t firstElement, const Elements& elements) {
    buffer.Update(firstElement, elements);
}

}

MeshStore::MeshStore(entt::registry& registry, GpuDevice& device) : _device{device}, _references{registry, *this} {}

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

    Upload(_positionBuffer, mesh.BaseVertex, vertices);
    Upload(_textureCoordBuffer, mesh.BaseVertex, textureCoords);
    Upload(_normalBuffer, mesh.BaseVertex, normals);
    Upload(_indexBuffer, mesh.FirstIndex, indices);

    return _meshes.Add(mesh);
}

void MeshStore::Update(const Handle<MeshAsset> handle, const std::span<const glm::vec3> vertices, const std::span<const glm::vec3> normals) {
    auto* const mesh{_meshes.Get(handle)};
    assert(mesh && vertices.size() == mesh->VertexCount && normals.size() == mesh->VertexCount);
    Upload(_positionBuffer, mesh->BaseVertex, vertices);
    Upload(_normalBuffer, mesh->BaseVertex, normals);
    mesh->Bounds = Box{vertices};
    ++_boundsVersion;
}

RawMeshData MeshStore::Read(const Handle<MeshAsset> handle) const {
    assert(_meshes.Get(handle));
    const auto& mesh{*_meshes.Get(handle)};
    RawMeshData rawMeshData{};
    rawMeshData.Vertices.resize(mesh.VertexCount);
    rawMeshData.TextureCoords.resize(mesh.VertexCount);
    rawMeshData.Normals.resize(mesh.VertexCount);
    rawMeshData.Indices.resize(mesh.IndexCount);
    auto& commands{_device.GetCommands()};
    commands.Read(_positionBuffer, mesh.BaseVertex * sizeof(glm::vec3), std::as_writable_bytes(std::span{rawMeshData.Vertices}));
    commands.Read(_textureCoordBuffer, mesh.BaseVertex * sizeof(glm::vec2), std::as_writable_bytes(std::span{rawMeshData.TextureCoords}));
    commands.Read(_normalBuffer, mesh.BaseVertex * sizeof(glm::vec3), std::as_writable_bytes(std::span{rawMeshData.Normals}));
    commands.Read(_indexBuffer, mesh.FirstIndex * sizeof(uint32_t), std::as_writable_bytes(std::span{rawMeshData.Indices}));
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

uint32_t MeshStore::GetBoundsVersion() const {
    return _boundsVersion;
}

const RangeAllocator& MeshStore::GetVertexRanges() const {
    return _vertexRanges;
}

const RangeAllocator& MeshStore::GetIndexRanges() const {
    return _indexRanges;
}

#pragma endregion

void MeshStore::SetBounds(const Handle<MeshAsset> handle, const Box& bounds) {
    auto* const mesh{_meshes.Get(handle)};
    assert(mesh);
    mesh->Bounds = bounds;
    ++_boundsVersion;
}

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

    const std::size_t oldCapacity{_vertexRanges.GetCapacity()};
    const std::size_t newCapacity{GetGrownCapacity(_vertexRanges.GetCapacity(), InitialVertexCapacity, count)};
    // The positions and the normals are also written by a compute shader that moves cloths.
    constexpr auto written{GpuBufferUsage::Vertex | GpuBufferUsage::Storage};
    _positionBuffer = GrowBuffer(_device, _positionBuffer, written, oldCapacity * sizeof(glm::vec3), newCapacity * sizeof(glm::vec3));
    _textureCoordBuffer = GrowBuffer(_device, _textureCoordBuffer, GpuBufferUsage::Vertex, oldCapacity * sizeof(glm::vec2), newCapacity * sizeof(glm::vec2));
    _normalBuffer = GrowBuffer(_device, _normalBuffer, written, oldCapacity * sizeof(glm::vec3), newCapacity * sizeof(glm::vec3));
    _vertexRanges.Grow(static_cast<uint32_t>(newCapacity));
    return *_vertexRanges.Allocate(count);
}

uint32_t MeshStore::_allocateIndices(const uint32_t count) {
    if (const auto offset{_indexRanges.Allocate(count)}) {
        return *offset;
    }

    const std::size_t oldCapacity{_indexRanges.GetCapacity()};
    const std::size_t newCapacity{GetGrownCapacity(_indexRanges.GetCapacity(), InitialIndexCapacity, count)};
    _indexBuffer = GrowBuffer(_device, _indexBuffer, GpuBufferUsage::Index, oldCapacity * sizeof(uint32_t), newCapacity * sizeof(uint32_t));
    _indexRanges.Grow(static_cast<uint32_t>(newCapacity));
    return *_indexRanges.Allocate(count);
}
