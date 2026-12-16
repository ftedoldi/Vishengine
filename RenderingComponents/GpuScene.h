#pragma once

#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"
#include "Platform/GlBuffer.h"
#include "RenderingComponents/CullingCounts.h"
#include "Shaders/Shader.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// Commands with the same material, drawn by a single multi-draw call. The material is on the GPU, at the place of its batch
// (SceneMaterials.glsl): only its textures are bound for it.
struct DrawBatch {
    Handle<MaterialAsset> Material{};
    uint32_t FirstCommand{};
    uint32_t CommandCount{};
};

// The (Mesh, Material, WorldTransform) entities of the registry, with the HiddenInLayers of them or of their node, mirrored in GPU buffers, so that the GPU itself can decide what to
// draw: for every view a compute shader tests the bounds of each instance and fills the instance counts of the indirect
// draw commands. The CPU only sends what changes.
//
// Changes are noticed through the registry signals: the components must be changed with registry.patch() or replace().
class GpuScene {
public:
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

    // Fills the draw commands of a view (any number, starting from 0) with the instances inside frustum that layer draws (see
    // HiddenInLayers).
    void Cull(std::size_t view, const Frustum& frustum, RenderLayer layer, const Shader& cullingShader);

    // Binds the vertex array, the instances, the materials and the draw commands of a view, as filled by the last Cull().
    void BindForDrawing(std::size_t view) const;

    // Draws part of the commands of the view that is bound: the front of their triangles, or both sides (see MaterialAsset::IsTwoSided).
    static void DrawCommands(uint32_t firstCommand, uint32_t commandCount, bool areTwoSided = false);

    // Draws all the commands of the view that is bound, each with the sides that its material shows: for the passes that do not need
    // the materials. A draw call for the one-sided ones and one for the others, as the batches are in that order.
    void DrawAllCommands() const;

#pragma endregion

#pragma region Getters

    // The ones with a two-sided material are last, as they were when the commands were made.
    [[nodiscard]] const std::vector<DrawBatch>& GetBatches() const;

    [[nodiscard]] uint32_t GetCommandCount() const;

    [[nodiscard]] uint32_t GetInstanceCount() const;

    // The entity of an instance, by its index on the GPU. Valid until the scene changes.
    [[nodiscard]] entt::entity GetInstanceEntity(uint32_t index) const;

    // Number of instances sent to the GPU by the last Update().
    [[nodiscard]] uint32_t GetUploadedInstanceCount() const;

#pragma endregion

    // The entities that passed the last culling of a view. Slow (it waits for the GPU): for tests and debugging.
    [[nodiscard]] std::vector<entt::entity> ReadVisibleEntities(std::size_t view) const;

    /**
     * @brief How much of what its layer draws the last culling of a view kept. Slow, it waits for the GPU: for debugging.
     * @param view A view culled since the last Update().
     * @return All zero kept when the view was never culled; the totals are then of every instance.
     */
    [[nodiscard]] CullingCounts ReadCullingCounts(std::size_t view) const;

private:
    // Defined in the .cpp, the only one that reads them. The vectors of them have no {}: GCC would need them complete here.
    struct InstanceData;
    struct DrawableInfo;
    struct DrawCommand;
    struct View;
    struct Drawable;
    struct MaterialData;

    static constexpr uint32_t NoCommand{static_cast<uint32_t>(-1)};

    static constexpr uint32_t NoSlot{static_cast<uint32_t>(-1)};

    struct DrawableKey {
        Handle<MeshAsset> Mesh{};
        Handle<MaterialAsset> Material{};

        auto operator<=>(const DrawableKey&) const = default;
    };

#pragma region Registry signals

    void _onComponentConstructed(entt::registry& registry, entt::entity entity);

    void _onComponentDestroyed(entt::registry& registry, entt::entity entity);

    void _onTransformUpdated(entt::registry& registry, entt::entity entity);

    // Its mesh or its material changed.
    void _onDrawableUpdated(entt::registry& registry, entt::entity entity);

    void _onHiddenLayersChanged(entt::registry& registry, entt::entity entity);

    void _onHiddenLayersDestroyed(entt::registry& registry, entt::entity entity);

    // Sets the hidden layers of the instance of entity, and of the ones of its meshes if it is a mesh node. Without leaving
    // out: the one entity whose HiddenInLayers is being destroyed.
    void _updateHiddenLayers(entt::entity entity, entt::entity leavingOut);

#pragma endregion

#pragma region Instances and drawables

    [[nodiscard]] uint32_t _findSlot(entt::entity entity) const;

    // The bits of the layers that do not draw a mesh entity: its own HiddenInLayers and the one of its node, but leavingOut's.
    [[nodiscard]] uint32_t _findHiddenLayers(entt::entity meshEntity, entt::entity leavingOut = entt::null) const;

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

    // The materials of the batches: needed when the batches, or a material, change.
    void _updateMaterials();

#pragma endregion

    entt::registry& _registry;

    const MeshStore& _meshes;

    const MaterialStore& _materials;

    // Copy of the instances on the GPU, and the entity each one belongs to.
    std::vector<InstanceData> _instances;
    std::vector<entt::entity> _instanceEntities{};

    // Slot in _instances by entity index.
    std::vector<uint32_t> _slots{};

    std::vector<uint32_t> _dirtySlots{};
    std::vector<bool> _isSlotDirty{};

    // By ID. The IDs of the drawables without instances are used again.
    std::vector<Drawable> _drawables;
    std::vector<uint32_t> _freeDrawableIDs{};
    std::map<DrawableKey, uint32_t> _drawableIDs{};

    bool _areCommandsDirty{true};

    // Copy of the drawables on the GPU, by ID.
    std::vector<DrawableInfo> _drawableInfos;

    // MeshStore::GetBoundsVersion() when the bounds were last copied.
    uint32_t _meshBoundsVersion{0};

    // MaterialStore::GetVersion() when the materials were last copied.
    uint32_t _materialVersion{0};

    // The commands with no instances, as they are before culling.
    std::vector<DrawCommand> _commands;

    std::vector<DrawBatch> _batches{};

    GlBuffer _instanceBuffer{GlBuffer::Create()};
    std::size_t _instanceCapacity{0};

    GlBuffer _drawableInfoBuffer{GlBuffer::Create()};

    GlBuffer _commandTemplateBuffer{GlBuffer::Create()};

    // One for each batch, in their order.
    GlBuffer _materialBuffer{GlBuffer::Create()};

    std::vector<View> _views;

    std::size_t _acquiredViewCount{0};

    uint32_t _uploadedInstanceCount{0};
};
