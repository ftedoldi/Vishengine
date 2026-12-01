#pragma once

#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"
#include "Shaders/Shader.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

// The (Mesh, WorldTransform) entities of the registry, mirrored in GPU buffers, so that the GPU itself can decide what to
// draw: for every view a compute shader tests the bounds of each instance and fills the instance counts of the indirect
// draw commands. The CPU only sends what changes.
//
// Changes are noticed through the registry signals: a WorldTransform must be changed with registry.patch().
class GpuScene {
public:
    // Meshes with the same material, drawn by a single multi-draw call.
    struct Batch {
        // Any of the meshes: they all have the same material.
        uint32_t MeshID{};
        uint32_t FirstCommand{};
        uint32_t CommandCount{};
    };

    GpuScene(entt::registry& registry, const MeshController& meshController, const MaterialController& materialController);

    ~GpuScene();

    GpuScene(const GpuScene&) = delete;
    GpuScene& operator=(const GpuScene&) = delete;

    // Sends the changes since the last call to the GPU. Must be called once per frame, before culling.
    void Update();

    // A view that has not been used yet since the last Update(). They are numbered from 0.
    [[nodiscard]] std::size_t AcquireView() { return _acquiredViewCount++; }

    // Fills the draw commands of a view (any number, starting from 0) with the instances inside frustum.
    void Cull(std::size_t view, const Frustum& frustum, const Shader& cullingShader);

    // Binds the vertex array, the instances and the draw commands of a view, as filled by the last Cull().
    void BindForDrawing(std::size_t view) const;

    // Draws part of the commands of the view that is bound.
    static void DrawCommands(uint32_t firstCommand, uint32_t commandCount);

    [[nodiscard]] const std::vector<Batch>& GetBatches() const { return _batches; }

    [[nodiscard]] uint32_t GetCommandCount() const { return static_cast<uint32_t>(_commands.size()); }

    [[nodiscard]] uint32_t GetInstanceCount() const { return static_cast<uint32_t>(_instances.size()); }

    // The entity of an instance, by its index on the GPU. Valid until the scene changes.
    [[nodiscard]] entt::entity GetInstanceEntity(const uint32_t index) const { return _instanceEntities[index]; }

    // Number of instances sent to the GPU by the last Update().
    [[nodiscard]] uint32_t GetUploadedInstanceCount() const { return _uploadedInstanceCount; }

    // The entities that passed the last culling of a view. Slow (it waits for the GPU): for tests and debugging.
    [[nodiscard]] std::vector<entt::entity> ReadVisibleEntities(std::size_t view) const;

private:
    // The structures below have the same layout in the shaders (std430).
    struct InstanceData {
        glm::vec4 WorldPositionAndScale{};
        glm::vec4 WorldRotation{};
        uint32_t MeshID{};
        uint32_t Padding[3]{};
    };

    static constexpr uint32_t NoCommand{static_cast<uint32_t>(-1)};

    struct MeshInfo {
        // Local space bounds.
        glm::vec4 BoundsCenter{};
        glm::vec4 BoundsExtent{};
        // NoCommand when the mesh has nothing to draw.
        uint32_t CommandIndex{NoCommand};
        // Where the visible instances of the mesh are listed.
        uint32_t BaseInstance{};
        uint32_t Padding[2]{};
    };

    // Layout required by glMultiDrawElementsIndirect.
    struct DrawCommand {
        uint32_t IndexCount{};
        uint32_t InstanceCount{};
        uint32_t FirstIndex{};
        int32_t BaseVertex{};
        uint32_t BaseInstance{};
    };

    struct View {
        uint32_t CommandBuffer{};
        std::size_t CommandCapacity{};
        // Indices of the visible instances, grouped by mesh.
        uint32_t VisibleInstanceBuffer{};
        std::size_t VisibleInstanceCapacity{};
    };

    static constexpr uint32_t NoSlot{static_cast<uint32_t>(-1)};

    void _onComponentConstructed(entt::registry& registry, entt::entity entity);

    void _onComponentDestroyed(entt::registry& registry, entt::entity entity);

    void _onTransformUpdated(entt::registry& registry, entt::entity entity);

    void _onMeshUpdated(entt::registry& registry, entt::entity entity);

    [[nodiscard]] uint32_t _findSlot(entt::entity entity) const;

    void _add(entt::entity entity);

    void _remove(entt::entity entity);

    void _markDirty(uint32_t slot);

    void _updateInstances();

    // Rebuilds the draw commands and the batches: needed when meshes, instance counts or materials change.
    void _updateCommands();

    entt::registry& _registry;

    const MeshController& _meshController;

    const MaterialController& _materialController;

    // Copy of the instances on the GPU, and the entity each one belongs to.
    std::vector<InstanceData> _instances{};
    std::vector<entt::entity> _instanceEntities{};

    // Slot in _instances by entity index.
    std::vector<uint32_t> _slots{};

    std::vector<uint32_t> _dirtySlots{};
    std::vector<bool> _isSlotDirty{};

    // Number of instances by mesh ID.
    std::vector<uint32_t> _meshInstanceCounts{};

    bool _areCommandsDirty{true};

    uint64_t _materialsRevision{0};

    // The commands with no instances, as they are before culling.
    std::vector<DrawCommand> _commands{};

    std::vector<Batch> _batches{};

    uint32_t _instanceBuffer{};
    std::size_t _instanceCapacity{0};

    uint32_t _meshInfoBuffer{};

    uint32_t _commandTemplateBuffer{};

    std::vector<View> _views{};

    std::size_t _acquiredViewCount{0};

    uint32_t _uploadedInstanceCount{0};
};
