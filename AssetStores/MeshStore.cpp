#include "MeshStore.h"

#include "glad/gl.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <span>

namespace {

constexpr uint32_t PositionBinding{0};
constexpr uint32_t TextureCoordBinding{1};
constexpr uint32_t NormalBinding{2};

constexpr uint32_t InitialVertexCapacity{1u << 16};
constexpr uint32_t InitialIndexCapacity{1u << 18};

// Returns a larger buffer with the same contents, and deletes buffer.
[[nodiscard]] uint32_t GrowBuffer(const uint32_t buffer, const std::size_t oldSizeBytes, const std::size_t newSizeBytes) {
    uint32_t newBuffer{};
    glCreateBuffers(1, &newBuffer);
    glNamedBufferStorage(newBuffer, static_cast<GLsizeiptr>(newSizeBytes), nullptr, GL_DYNAMIC_STORAGE_BIT);
    if (buffer != 0) {
        glCopyNamedBufferSubData(buffer, newBuffer, 0, 0, static_cast<GLsizeiptr>(oldSizeBytes));
        glDeleteBuffers(1, &buffer);
    }
    return newBuffer;
}

uint32_t GetGrownCapacity(const uint32_t capacity, const uint32_t initialCapacity, const uint32_t neededSize) {
    return std::max({initialCapacity, capacity * 2, capacity + neededSize});
}

// Elements: a vector, a span, an array.
template<std::ranges::contiguous_range Elements>
    requires std::ranges::sized_range<Elements>
void Upload(const uint32_t buffer, const uint32_t firstElement, const Elements& elements) {
    constexpr auto elementSize{sizeof(std::ranges::range_value_t<Elements>)};
    glNamedBufferSubData(buffer, static_cast<GLintptr>(firstElement * elementSize), static_cast<GLsizeiptr>(std::ranges::size(elements) * elementSize),
                         std::ranges::data(elements));
}

// Fills elements, which already has the size to read.
template<typename T>
void Download(const uint32_t buffer, const uint32_t firstElement, const std::span<T> elements) {
    glGetNamedBufferSubData(buffer, static_cast<GLintptr>(firstElement * sizeof(T)), static_cast<GLsizeiptr>(elements.size_bytes()), elements.data());
}

}

MeshStore::MeshStore(entt::registry& registry) : _references{registry, *this} {}

MeshStore::~MeshStore() {
    if (_vertexArray != 0) {
        glDeleteVertexArrays(1, &_vertexArray);
        glDeleteBuffers(1, &_positionBuffer);
        glDeleteBuffers(1, &_textureCoordBuffer);
        glDeleteBuffers(1, &_normalBuffer);
        glDeleteBuffers(1, &_indexBuffer);
    }
}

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
    Download(_positionBuffer, mesh.BaseVertex, std::span{rawMeshData.Vertices});
    Download(_textureCoordBuffer, mesh.BaseVertex, std::span{rawMeshData.TextureCoords});
    Download(_normalBuffer, mesh.BaseVertex, std::span{rawMeshData.Normals});
    Download(_indexBuffer, mesh.FirstIndex, std::span{rawMeshData.Indices});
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

uint32_t MeshStore::GetPositionBuffer() const {
    return _positionBuffer;
}

uint32_t MeshStore::GetNormalBuffer() const {
    return _normalBuffer;
}

uint32_t MeshStore::GetBoundsVersion() const {
    return _boundsVersion;
}

uint32_t MeshStore::GetVertexArray() const {
    return _vertexArray;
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
    _positionBuffer = GrowBuffer(_positionBuffer, oldCapacity * sizeof(glm::vec3), newCapacity * sizeof(glm::vec3));
    _textureCoordBuffer = GrowBuffer(_textureCoordBuffer, oldCapacity * sizeof(glm::vec2), newCapacity * sizeof(glm::vec2));
    _normalBuffer = GrowBuffer(_normalBuffer, oldCapacity * sizeof(glm::vec3), newCapacity * sizeof(glm::vec3));
    _vertexRanges.Grow(static_cast<uint32_t>(newCapacity));

    _createVertexArray();
    glVertexArrayVertexBuffer(_vertexArray, PositionBinding, _positionBuffer, 0, sizeof(glm::vec3));
    glVertexArrayVertexBuffer(_vertexArray, TextureCoordBinding, _textureCoordBuffer, 0, sizeof(glm::vec2));
    glVertexArrayVertexBuffer(_vertexArray, NormalBinding, _normalBuffer, 0, sizeof(glm::vec3));
    return *_vertexRanges.Allocate(count);
}

uint32_t MeshStore::_allocateIndices(const uint32_t count) {
    if (const auto offset{_indexRanges.Allocate(count)}) {
        return *offset;
    }

    const std::size_t oldCapacity{_indexRanges.GetCapacity()};
    const std::size_t newCapacity{GetGrownCapacity(_indexRanges.GetCapacity(), InitialIndexCapacity, count)};
    _indexBuffer = GrowBuffer(_indexBuffer, oldCapacity * sizeof(uint32_t), newCapacity * sizeof(uint32_t));
    _indexRanges.Grow(static_cast<uint32_t>(newCapacity));

    _createVertexArray();
    glVertexArrayElementBuffer(_vertexArray, _indexBuffer);
    return *_indexRanges.Allocate(count);
}

void MeshStore::_createVertexArray() {
    if (_vertexArray != 0) {
        return;
    }
    // Modern openGL: see https://github.com/fendevel/Guide-to-Modern-OpenGL-Functions for reference
    glCreateVertexArrays(1, &_vertexArray);
    for (const auto attribute : {PositionBinding, TextureCoordBinding, NormalBinding}) {
        glEnableVertexArrayAttrib(_vertexArray, attribute);
        glVertexArrayAttribFormat(_vertexArray, attribute, attribute == TextureCoordBinding ? 2 : 3, GL_FLOAT, GL_FALSE, 0);
        glVertexArrayAttribBinding(_vertexArray, attribute, attribute);
    }
}
