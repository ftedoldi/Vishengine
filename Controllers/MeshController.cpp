#include "MeshController.h"

#include "glad/gl.h"

#include <cassert>

namespace {

void DeleteGpuData(const MeshGpuData& gpuData) {
    glDeleteVertexArrays(1, &gpuData.Vao);
    glDeleteBuffers(1, &gpuData.Vbo);
    glDeleteBuffers(1, &gpuData.Ebo);
}

}

MeshController::MeshController(entt::registry& registry) : _registry{registry} {
    registry.on_construct<Mesh>().connect<&MeshController::_onMeshConstructed>(this);
    registry.on_destroy<Mesh>().connect<&MeshController::_onMeshDestroyed>(this);
}

MeshController::~MeshController() {
    _registry.on_construct<Mesh>().disconnect(this);
    _registry.on_destroy<Mesh>().disconnect(this);

    for (const auto& [meshID, gpuData] : _meshIDToGpuData) {
        DeleteGpuData(gpuData);
    }
}

Mesh MeshController::CreateMesh(RawMeshData&& rawMeshData) {
    MeshGpuData gpuData{};

    auto& vbo{gpuData.Vbo};
    auto& ebo{gpuData.Ebo};
    auto& vao{gpuData.Vao};

    const auto& vertices{rawMeshData.Vertices};
    const auto& textureCoords{rawMeshData.TextureCoords};
    const auto& indices{rawMeshData.Indices};
    const auto& normals{rawMeshData.Normals};

    assert(!vertices.empty() && !indices.empty());
    assert(textureCoords.size() == vertices.size());
    assert(normals.size() == vertices.size());
    
    // Modern openGL: see https://github.com/fendevel/Guide-to-Modern-OpenGL-Functions for reference
    glCreateBuffers(1, &vbo);
    
    // Loads the vertices in the VBO
    const auto verticesSize{vertices.size() * sizeof(glm::vec3)};
    const auto texCoordsSize{textureCoords.size() * sizeof(glm::vec2)};
    const auto normalsSize{normals.size() * sizeof(glm::vec3)};

    const auto totalSize{verticesSize + texCoordsSize + normalsSize};

    glNamedBufferData(vbo, totalSize, nullptr, GL_STATIC_DRAW);
    glNamedBufferSubData(vbo, 0, verticesSize, &vertices[0]);
    glNamedBufferSubData(vbo, verticesSize, texCoordsSize, &textureCoords[0]);
    glNamedBufferSubData(vbo, verticesSize + texCoordsSize, normalsSize, &normals[0]);

    glCreateBuffers(1, &ebo);
    // Loads the indices in the VBO
    glNamedBufferData(ebo, sizeof(unsigned int) * indices.size(), &indices[0], GL_STATIC_DRAW);

    glCreateVertexArrays(1, &vao);
    // Lets vao know about the stride size for the vertices in the VBO
    glVertexArrayVertexBuffer(vao, 0, vbo, 0, sizeof(glm::vec3));
    glVertexArrayVertexBuffer(vao, 1, vbo, verticesSize, sizeof(glm::vec2));
    glVertexArrayVertexBuffer(vao, 2, vbo, verticesSize + texCoordsSize, sizeof(glm::vec3));

    // Bind the EBO to the VAO
    glVertexArrayElementBuffer(vao, ebo);

    glEnableVertexArrayAttrib(vao, 0);
    glEnableVertexArrayAttrib(vao, 1);
    glEnableVertexArrayAttrib(vao, 2);

    glVertexArrayAttribFormat(vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
    glVertexArrayAttribFormat(vao, 1, 2, GL_FLOAT, GL_FALSE, 0);
    glVertexArrayAttribFormat(vao, 2, 3, GL_FLOAT, GL_FALSE, 0);

    glVertexArrayAttribBinding(vao, 0, 0);
    glVertexArrayAttribBinding(vao, 1, 1);
    glVertexArrayAttribBinding(vao, 2, 2);

    gpuData.IndexCount = static_cast<uint32_t>(indices.size());

    _meshIDToGpuData.emplace(_nextMeshId, gpuData);
    _meshIDToReferenceCount.emplace(_nextMeshId, 0);
    return Mesh{_nextMeshId++};
}

const MeshGpuData& MeshController::GetMeshGpuData(const uint32_t meshID) const {
    assert(_meshIDToGpuData.contains(meshID));

    return _meshIDToGpuData.at(meshID);
}

void MeshController::_deleteMesh(const uint32_t meshID) {
    assert(_meshIDToGpuData.contains(meshID));

    DeleteGpuData(_meshIDToGpuData.at(meshID));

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
