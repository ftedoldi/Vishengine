#pragma once

#include "Components/Mesh.h"
#include "DataStructures/Box.h"
#include "DataStructures/RangeAllocator.h"

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

#include <ankerl/unordered_dense.h>
#include <entt/entt.hpp>

#include <vector>

// Where the geometry of a mesh is, in the buffers shared by all the meshes.
struct MeshGpuData {
    uint32_t BaseVertex{0};
    uint32_t VertexCount{0};
    uint32_t FirstIndex{0};
    uint32_t IndexCount{0};

    // Local space bounds.
    Box Bounds{};
};

// CPU-side geometry, only used to create a mesh: it is not kept once uploaded to the GPU.
struct RawMeshData {
    std::vector<glm::vec3> Vertices{};
    std::vector<uint32_t> Indices{};
    std::vector<glm::vec2> TextureCoords{};
    std::vector<glm::vec3> Normals{};
};

// Owns the GPU geometry of every mesh. A mesh can be shared by several Mesh components (instancing): its geometry is
// released when the last Mesh component referencing it is destroyed.
// All the meshes live in the same buffers, so that a single (indirect) draw call can draw many of them.
class MeshController {
public:
    explicit MeshController(entt::registry& registry);

    ~MeshController();

    MeshController(const MeshController&) = delete;
    MeshController& operator=(const MeshController&) = delete;

    Mesh CreateMesh(RawMeshData&& rawMeshData);

    [[nodiscard]] bool HasMesh(uint32_t meshID) const;

    [[nodiscard]] const MeshGpuData& GetMeshGpuData(uint32_t meshID) const;

    // The vertex array with the buffers of all the meshes (0 until the first mesh is created).
    // Attributes: 0 position, 1 texture coordinates, 2 normal.
    [[nodiscard]] uint32_t GetVertexArray() const { return _vertexArray; }

    // Reads the geometry back from the GPU. Slow: it waits for the GPU.
    [[nodiscard]] RawMeshData ReadMesh(uint32_t meshID) const;

    [[nodiscard]] const RangeAllocator& GetVertexRanges() const { return _vertexRanges; }

    [[nodiscard]] const RangeAllocator& GetIndexRanges() const { return _indexRanges; }

private:
    void _deleteMesh(uint32_t meshID);

    void _onMeshConstructed(entt::registry& registry, entt::entity meshEntity);

    void _onMeshDestroyed(entt::registry& registry, entt::entity meshEntity);

    // Allocate a range, growing the buffers when there is no space left.
    [[nodiscard]] uint32_t _allocateVertices(uint32_t count);

    [[nodiscard]] uint32_t _allocateIndices(uint32_t count);

    void _createVertexArray();

    ankerl::unordered_dense::map<uint32_t, MeshGpuData> _meshIDToGpuData{};

    // Number of Mesh components referencing each mesh.
    ankerl::unordered_dense::map<uint32_t, uint32_t> _meshIDToReferenceCount{};

    uint32_t _nextMeshId{0};

    uint32_t _vertexArray{0};

    uint32_t _positionBuffer{0};

    uint32_t _textureCoordBuffer{0};

    uint32_t _normalBuffer{0};

    uint32_t _indexBuffer{0};

    RangeAllocator _vertexRanges{};

    RangeAllocator _indexRanges{};

    entt::registry& _registry;
};
