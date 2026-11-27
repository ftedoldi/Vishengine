#pragma once

#include "Components/Mesh.h"

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

#include <ankerl/unordered_dense.h>
#include <entt/entt.hpp>

#include <vector>

struct MeshGpuData {
    uint32_t Vbo{0};
    uint32_t Vao{0};
    uint32_t Ebo{0};
    uint32_t IndexCount{0};
};

// CPU-side geometry, only used to create a mesh: it is not kept once uploaded to the GPU.
struct RawMeshData {
    std::vector<glm::vec3> Vertices{};
    std::vector<uint32_t> Indices{};
    std::vector<glm::vec2> TextureCoords{};
    std::vector<glm::vec3> Normals{};
};

struct InstanceData {
    glm::vec4 WorldPositionAndScale{};
    glm::vec4 WorldRotation{};
};

// Owns the GPU geometry of every mesh. A mesh can be shared by several Mesh components (instancing): its GPU data is
// released when the last Mesh component referencing it is destroyed.
class MeshController {
public:
    explicit MeshController(entt::registry& registry);

    ~MeshController();

    MeshController(const MeshController&) = delete;
    MeshController& operator=(const MeshController&) = delete;

    Mesh CreateMesh(RawMeshData&& rawMeshData);

    [[nodiscard]] const MeshGpuData& GetMeshGpuData(uint32_t meshID) const;

private:
    void _deleteMesh(uint32_t meshID);

    void _onMeshConstructed(entt::registry& registry, entt::entity meshEntity);

    void _onMeshDestroyed(entt::registry& registry, entt::entity meshEntity);

    ankerl::unordered_dense::map<uint32_t, MeshGpuData> _meshIDToGpuData{};

    // Number of Mesh components referencing each mesh.
    ankerl::unordered_dense::map<uint32_t, uint32_t> _meshIDToReferenceCount{};

    uint32_t _nextMeshId{0};

    entt::registry& _registry;
};
