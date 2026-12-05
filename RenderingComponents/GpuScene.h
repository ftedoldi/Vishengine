#pragma once

#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"
#include "Platform/GlBuffer.h"
#include "Shaders/Shader.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// The (Mesh, Material, WorldTransform) entities of the registry, mirrored in GPU buffers, so that the GPU itself can decide what to
// draw: for every view a compute shader tests the bounds of each instance and fills the instance counts of the indirect
// draw commands. The CPU only sends what changes.
//
// Changes are noticed through the registry signals: the components must be changed with registry.patch() or replace().
class GpuScene {
public:
    // Commands with the same material, drawn by a single multi-draw call.
    struct Batch {
        Handle<MaterialAsset> Material{};
        uint32_t FirstCommand{};
        uint32_t CommandCount{};
    };

    GpuScene(entt::registry& registry, const MeshStore& meshes, const MaterialStore& materials);

    ~GpuScene();

    GpuScene(const GpuScene&) = delete;

    GpuScene& operator=(const GpuScene&) = delete;

    GpuScene(GpuScene&&) = delete;

    GpuScene& operator=(GpuScene&&) = delete;

#pragma region Frame

    // Sends the changes since the last call to the GPU. Must be called once per frame, before culling.
    void Update();

    // A view that has not been used yet since the last Update(). They are numbered from 0.
    [[nodiscard]] std::size_t AcquireView();

    // Fills the draw commands of a view (any number, starting from 0) with the instances inside frustum.
    void Cull(std::size_t view, const Frustum& frustum, const Shader& cullingShader);

    // Binds the vertex array, the instances and the draw commands of a view, as filled by the last Cull().
    void BindForDrawing(std::size_t view) const;

    // Draws part of the commands of the view that is bound: the front of their triangles, or both sides (see MaterialAsset::IsTwoSided).
    static void DrawCommands(uint32_t firstCommand, uint32_t commandCount, bool areTwoSided = false);

    // Draws all the commands of the view that is bound, each with the sides that its material shows: for the passes that do not need
    // the materials. A draw call for the one-sided ones and one for the others, as the batches are in that order.
    void DrawAllCommands() const;

#pragma endregion

#pragma region Getters

    // The ones with a two-sided material are last, as they were when the commands were made.
    [[nodiscard]] const std::vector<Batch>& GetBatches() const;

    [[nodiscard]] uint32_t GetCommandCount() const;

    [[nodiscard]] uint32_t GetInstanceCount() const;

    // The entity of an instance, by its index on the GPU. Valid until the scene changes.
    [[nodiscard]] entt::entity GetInstanceEntity(uint32_t index) const;

    // Number of instances sent to the GPU by the last Update().
    [[nodiscard]] uint32_t GetUploadedInstanceCount() const;

#pragma endregion

    // The entities that passed the last culling of a view. Slow (it waits for the GPU): for tests and debugging.
    [[nodiscard]] std::vector<entt::entity> ReadVisibleEntities(std::size_t view) const;

private:
    // The structures below have the same layout in the shaders (std430).
    struct InstanceData {
        glm::vec4 WorldPositionAndScale{};
        glm::vec4 WorldRotation{};
        uint32_t DrawableID{};
        std::array<uint32_t, 3> Padding{};
    };
    static_assert(sizeof(InstanceData) == 48 && alignof(InstanceData) == 4, "InstanceData must match its std430 layout in the shaders");

    static constexpr uint32_t NoCommand{static_cast<uint32_t>(-1)};

    // A mesh with a material: it is drawn by one command.
    struct DrawableInfo {
        // Local space bounds of the mesh.
        glm::vec4 BoundsCenter{};
        glm::vec4 BoundsExtent{};
        // NoCommand when there is nothing to draw.
        uint32_t CommandIndex{NoCommand};
        // Where the visible instances of the drawable are listed.
        uint32_t BaseInstance{};
        std::array<uint32_t, 2> Padding{};
    };
    static_assert(sizeof(DrawableInfo) == 48 && alignof(DrawableInfo) == 4, "DrawableInfo must match its std430 layout in the shaders");

    // Layout required by glMultiDrawElementsIndirect.
    struct DrawCommand {
        uint32_t IndexCount{};
        uint32_t InstanceCount{};
        uint32_t FirstIndex{};
        int32_t BaseVertex{};
        uint32_t BaseInstance{};
    };
    static_assert(sizeof(DrawCommand) == 20, "DrawCommand must be the five integers of glMultiDrawElementsIndirect");

    struct View {
        GlBuffer CommandBuffer{GlBuffer::Create()};
        std::size_t CommandCapacity{};
        // Indices of the visible instances, grouped by drawable.
        GlBuffer VisibleInstanceBuffer{GlBuffer::Create()};
        std::size_t VisibleInstanceCapacity{};
    };

    static constexpr uint32_t NoSlot{static_cast<uint32_t>(-1)};

    struct DrawableKey {
        Handle<MeshAsset> Mesh{};
        Handle<MaterialAsset> Material{};

        auto operator<=>(const DrawableKey&) const = default;
    };

    struct Drawable {
        DrawableKey Key{};
        // 0 when the ID is free.
        uint32_t InstanceCount{0};
    };

#pragma region Registry signals

    void _onComponentConstructed(entt::registry& registry, entt::entity entity);

    void _onComponentDestroyed(entt::registry& registry, entt::entity entity);

    void _onTransformUpdated(entt::registry& registry, entt::entity entity);

    // Its mesh or its material changed.
    void _onDrawableUpdated(entt::registry& registry, entt::entity entity);

#pragma endregion

#pragma region Instances and drawables

    [[nodiscard]] uint32_t _findSlot(entt::entity entity) const;

    void _add(entt::entity entity);

    void _remove(entt::entity entity);

    void _markDirty(uint32_t slot);

    // The ID of the drawable, new if needed, with one more instance.
    [[nodiscard]] uint32_t _addToDrawable(const DrawableKey& key);

    void _removeFromDrawable(uint32_t drawableID);

#pragma endregion

#pragma region Uploads

    void _updateInstances();

    // Rebuilds the draw commands and the batches: needed when the drawables, or their instance counts, change.
    void _updateCommands();

    // Only the bounds of the drawables, where the meshes are now: needed when a mesh changes shape, which a cloth does at every frame.
    void _updateBounds();

#pragma endregion

    entt::registry& _registry;

    const MeshStore& _meshes;

    const MaterialStore& _materials;

    // Copy of the instances on the GPU, and the entity each one belongs to.
    std::vector<InstanceData> _instances{};
    std::vector<entt::entity> _instanceEntities{};

    // Slot in _instances by entity index.
    std::vector<uint32_t> _slots{};

    std::vector<uint32_t> _dirtySlots{};
    std::vector<bool> _isSlotDirty{};

    // By ID. The IDs of the drawables without instances are used again.
    std::vector<Drawable> _drawables{};
    std::vector<uint32_t> _freeDrawableIDs{};
    std::map<DrawableKey, uint32_t> _drawableIDs{};

    bool _areCommandsDirty{true};

    // Copy of the drawables on the GPU, by ID.
    std::vector<DrawableInfo> _drawableInfos{};

    // MeshStore::GetBoundsVersion() when the bounds were last copied.
    uint32_t _meshBoundsVersion{0};

    // The commands with no instances, as they are before culling.
    std::vector<DrawCommand> _commands{};

    std::vector<Batch> _batches{};

    GlBuffer _instanceBuffer{GlBuffer::Create()};
    std::size_t _instanceCapacity{0};

    GlBuffer _drawableInfoBuffer{GlBuffer::Create()};

    GlBuffer _commandTemplateBuffer{GlBuffer::Create()};

    std::vector<View> _views{};

    std::size_t _acquiredViewCount{0};

    uint32_t _uploadedInstanceCount{0};
};
