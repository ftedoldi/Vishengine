#include "MeshController.h"

#include "glad/gl.h"

#include <algorithm>
#include <cassert>

namespace {

constexpr uint32_t PositionBinding{0};
constexpr uint32_t TextureCoordBinding{1};
constexpr uint32_t NormalBinding{2};

constexpr uint32_t InitialVertexCapacity{1u << 16};
constexpr uint32_t InitialIndexCapacity{1u << 18};

// Replaces buffer with a larger one with the same contents.
void GrowBuffer(uint32_t& buffer, const std::size_t oldSizeBytes, const std::size_t newSizeBytes) {
    uint32_t newBuffer{};
    glCreateBuffers(1, &newBuffer);
    glNamedBufferStorage(newBuffer, static_cast<GLsizeiptr>(newSizeBytes), nullptr, GL_DYNAMIC_STORAGE_BIT);
    if (buffer != 0) {
        glCopyNamedBufferSubData(buffer, newBuffer, 0, 0, static_cast<GLsizeiptr>(oldSizeBytes));
        glDeleteBuffers(1, &buffer);
    }
    buffer = newBuffer;
}

uint32_t GetGrownCapacity(const uint32_t capacity, const uint32_t initialCapacity, const uint32_t neededSize) {
    return std::max({initialCapacity, capacity * 2, capacity + neededSize});
}

template<typename T>
void Upload(const uint32_t buffer, const uint32_t firstElement, const std::vector<T>& elements) {
    glNamedBufferSubData(buffer, static_cast<GLintptr>(firstElement * sizeof(T)), static_cast<GLsizeiptr>(elements.size() * sizeof(T)), elements.data());
}

template<typename T>
void Download(const uint32_t buffer, const uint32_t firstElement, std::vector<T>& elements) {
    glGetNamedBufferSubData(buffer, static_cast<GLintptr>(firstElement * sizeof(T)), static_cast<GLsizeiptr>(elements.size() * sizeof(T)), elements.data());
}

}

MeshController::MeshController(entt::registry& registry) : _registry{registry} {
    registry.on_construct<Mesh>().connect<&MeshController::_onMeshConstructed>(this);
    registry.on_destroy<Mesh>().connect<&MeshController::_onMeshDestroyed>(this);
}

MeshController::~MeshController() {
    _registry.on_construct<Mesh>().disconnect(this);
    _registry.on_destroy<Mesh>().disconnect(this);

    if (_vertexArray != 0) {
        glDeleteVertexArrays(1, &_vertexArray);
        glDeleteBuffers(1, &_positionBuffer);
        glDeleteBuffers(1, &_textureCoordBuffer);
        glDeleteBuffers(1, &_normalBuffer);
        glDeleteBuffers(1, &_indexBuffer);
    }
}

Mesh MeshController::CreateMesh(RawMeshData&& rawMeshData) {
    const auto& vertices{rawMeshData.Vertices};
    const auto& textureCoords{rawMeshData.TextureCoords};
    const auto& indices{rawMeshData.Indices};
    const auto& normals{rawMeshData.Normals};

    assert(!vertices.empty() && !indices.empty());
    assert(textureCoords.size() == vertices.size());
    assert(normals.size() == vertices.size());

    MeshGpuData gpuData{};
    gpuData.VertexCount = static_cast<uint32_t>(vertices.size());
    gpuData.IndexCount = static_cast<uint32_t>(indices.size());
    gpuData.Bounds = Box{vertices};
    gpuData.BaseVertex = _allocateVertices(gpuData.VertexCount);
    gpuData.FirstIndex = _allocateIndices(gpuData.IndexCount);

    Upload(_positionBuffer, gpuData.BaseVertex, vertices);
    Upload(_textureCoordBuffer, gpuData.BaseVertex, textureCoords);
    Upload(_normalBuffer, gpuData.BaseVertex, normals);
    Upload(_indexBuffer, gpuData.FirstIndex, indices);

    _meshIDToGpuData.emplace(_nextMeshId, gpuData);
    _meshIDToReferenceCount.emplace(_nextMeshId, 0);
    return Mesh{_nextMeshId++};
}

bool MeshController::HasMesh(const uint32_t meshID) const {
    return _meshIDToGpuData.contains(meshID);
}

const MeshGpuData& MeshController::GetMeshGpuData(const uint32_t meshID) const {
    assert(_meshIDToGpuData.contains(meshID));

    return _meshIDToGpuData.at(meshID);
}

RawMeshData MeshController::ReadMesh(const uint32_t meshID) const {
    const auto& gpuData{GetMeshGpuData(meshID)};
    RawMeshData rawMeshData{};
    rawMeshData.Vertices.resize(gpuData.VertexCount);
    rawMeshData.TextureCoords.resize(gpuData.VertexCount);
    rawMeshData.Normals.resize(gpuData.VertexCount);
    rawMeshData.Indices.resize(gpuData.IndexCount);
    Download(_positionBuffer, gpuData.BaseVertex, rawMeshData.Vertices);
    Download(_textureCoordBuffer, gpuData.BaseVertex, rawMeshData.TextureCoords);
    Download(_normalBuffer, gpuData.BaseVertex, rawMeshData.Normals);
    Download(_indexBuffer, gpuData.FirstIndex, rawMeshData.Indices);
    return rawMeshData;
}

void MeshController::_deleteMesh(const uint32_t meshID) {
    assert(_meshIDToGpuData.contains(meshID));

    const auto& gpuData{_meshIDToGpuData.at(meshID)};
    _vertexRanges.Free(gpuData.BaseVertex, gpuData.VertexCount);
    _indexRanges.Free(gpuData.FirstIndex, gpuData.IndexCount);

    _meshIDToGpuData.erase(meshID);
    _meshIDToReferenceCount.erase(meshID);
}

void MeshController::_onMeshConstructed(entt::registry& registry, const entt::entity meshEntity) {
    ++_meshIDToReferenceCount[registry.get<Mesh>(meshEntity).MeshID];
}

void MeshController::_onMeshDestroyed(entt::registry& registry, const entt::entity meshEntity) {
    const auto meshID{registry.get<Mesh>(meshEntity).MeshID};
    const auto it{_meshIDToReferenceCount.find(meshID)};
    if (it == _meshIDToReferenceCount.end()) {
        return;
    }

    // The mesh may be instanced by other entities: only release the GPU data with its last user.
    if (--it->second == 0) {
        _deleteMesh(meshID);
    }
}

uint32_t MeshController::_allocateVertices(const uint32_t count) {
    if (const auto offset{_vertexRanges.Allocate(count)}) {
        return *offset;
    }

    const std::size_t oldCapacity{_vertexRanges.GetCapacity()};
    const std::size_t newCapacity{GetGrownCapacity(_vertexRanges.GetCapacity(), InitialVertexCapacity, count)};
    GrowBuffer(_positionBuffer, oldCapacity * sizeof(glm::vec3), newCapacity * sizeof(glm::vec3));
    GrowBuffer(_textureCoordBuffer, oldCapacity * sizeof(glm::vec2), newCapacity * sizeof(glm::vec2));
    GrowBuffer(_normalBuffer, oldCapacity * sizeof(glm::vec3), newCapacity * sizeof(glm::vec3));
    _vertexRanges.Grow(static_cast<uint32_t>(newCapacity));

    _createVertexArray();
    glVertexArrayVertexBuffer(_vertexArray, PositionBinding, _positionBuffer, 0, sizeof(glm::vec3));
    glVertexArrayVertexBuffer(_vertexArray, TextureCoordBinding, _textureCoordBuffer, 0, sizeof(glm::vec2));
    glVertexArrayVertexBuffer(_vertexArray, NormalBinding, _normalBuffer, 0, sizeof(glm::vec3));
    return *_vertexRanges.Allocate(count);
}

uint32_t MeshController::_allocateIndices(const uint32_t count) {
    if (const auto offset{_indexRanges.Allocate(count)}) {
        return *offset;
    }

    const std::size_t oldCapacity{_indexRanges.GetCapacity()};
    const std::size_t newCapacity{GetGrownCapacity(_indexRanges.GetCapacity(), InitialIndexCapacity, count)};
    GrowBuffer(_indexBuffer, oldCapacity * sizeof(uint32_t), newCapacity * sizeof(uint32_t));
    _indexRanges.Grow(static_cast<uint32_t>(newCapacity));

    _createVertexArray();
    glVertexArrayElementBuffer(_vertexArray, _indexBuffer);
    return *_indexRanges.Allocate(count);
}

void MeshController::_createVertexArray() {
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
