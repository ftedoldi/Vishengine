#pragma once

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "RenderingComponents/SceneDrawables.h"
#include "RenderingComponents/SceneDrawList.h"
#include "RenderingComponents/SceneInstances.h"

#include <entt/entt.hpp>

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

/// @brief The entities with a Mesh, a Material and a WorldTransform, mirrored on the GPU, which decides for each view what to draw.
/// @note It follows the signals of the registry: the components must be changed with registry.patch() or replace().
class GpuScene {
public:
    /// @param device It outlives the scene, as the registry and the stores.
    GpuScene(entt::registry& registry, GpuDevice& device, const MeshStore& meshes, const MaterialStore& materials);

    ~GpuScene();

    GpuScene(const GpuScene&) = delete("the signals of the registry refer to it");

    GpuScene& operator=(const GpuScene&) = delete("the signals of the registry refer to it");

    GpuScene(GpuScene&&) = delete("the signals of the registry refer to it");

    GpuScene& operator=(GpuScene&&) = delete("the signals of the registry refer to it");

#pragma region Frame

    /// @brief Sends what changed since the last call. Once in a frame, before culling.
    void Update();

    /// @brief A view that has not been used yet since the last Update(). They are numbered from 0.
    [[nodiscard]] std::size_t AcquireView();

    /// @brief Finds the instances inside a frustum, for a view (any number).
    /// @param cullingShader RenderShaders::Culling.
    void Cull(std::size_t view, const Frustum& frustum, const GpuPipeline& cullingShader);

    /// @brief The next draws are of what the last Cull() of a view found. Cull() ends it, also of another view.
    void BindForDrawing(std::size_t view);

    /// @brief Draws the view that is bound, with the pipeline in use, a batch after the other.
    /// @param bindTextures Called before each batch with its material. The rest of the material is on the GPU.
    template<std::invocable<const MaterialAsset&> BindTextures>
    void DrawBatches(const BindTextures& bindTextures) const;

    /// @brief Draws the view that is bound, with the pipeline in use, for a pass that needs no textures.
    void DrawWithoutTextures() const;

#pragma endregion

#pragma region Getters

    /// @brief The ones with a two-sided material are last, as they were when the commands were made.
    [[nodiscard]] const std::vector<DrawBatch>& GetBatches() const;

    [[nodiscard]] uint32_t GetCommandCount() const;

    [[nodiscard]] uint32_t GetInstanceCount() const;

    /// @brief The entity of an instance, by its index on the GPU. Valid until the scene changes.
    [[nodiscard]] entt::entity GetInstanceEntity(uint32_t index) const;

    /// @brief Number of instances sent to the GPU by the last Update().
    [[nodiscard]] uint32_t GetUploadedInstanceCount() const;

#pragma endregion

    /// @brief The entities that passed the last culling of a view: for tests and debugging.
    /// @note Waits for the GPU.
    [[nodiscard]] std::vector<entt::entity> ReadVisibleEntities(std::size_t view) const;

private:
    // What the culling writes for a view.
    struct View {
        GpuBuffer Commands;
        // The indices of the visible instances, grouped by drawable.
        GpuBuffer VisibleInstances;
    };

#pragma region Registry signals

    void _onComponentConstructed(entt::registry& registry, entt::entity entity);

    void _onComponentDestroyed(entt::registry& registry, entt::entity entity);

    void _onTransformUpdated(entt::registry& registry, entt::entity entity);

    // Its mesh or its material changed.
    void _onDrawableUpdated(entt::registry& registry, entt::entity entity);

#pragma endregion

    void _add(entt::entity entity);

    void _remove(entt::entity entity);

    // Draws commands of the view that is bound: the front of their triangles, or both sides.
    void _drawCommands(uint32_t firstCommand, uint32_t commandCount, bool areTwoSided) const;

    entt::registry& _registry;

    GpuDevice& _device;

    const MeshStore& _meshes;

    const MaterialStore& _materials;

    SceneInstances _instances;

    SceneDrawables _drawables{};

    SceneDrawList _drawList;

    // The drawables, or their instance counts, changed since the draw list was made.
    bool _isDrawListStale{true};

    // MeshStore::GetBoundsVersion() and MaterialStore::GetVersion() of what the draw list has.
    uint32_t _meshBoundsVersion{0};

    uint32_t _materialVersion{0};

    std::vector<View> _views{};

    // None after a Cull(), which binds buffers of its own.
    std::optional<std::size_t> _boundView{};

    std::size_t _acquiredViewCount{0};
};

template<std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::DrawBatches(const BindTextures& bindTextures) const {
    for (const DrawBatch& batch : GetBatches()) {
        // Not null: there is no batch for a material that has been released.
        const MaterialAsset* const material{_materials.Get(batch.Material)};
        assert(material);
        bindTextures(*material);
        _drawCommands(batch.FirstCommand, batch.CommandCount, material->IsTwoSided);
    }
}
