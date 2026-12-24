#pragma once

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "Components/RenderingComponents.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "RenderingComponents/CullingCounts.h"
#include "RenderingComponents/SceneCopies.h"
#include "RenderingComponents/SceneDrawables.h"
#include "RenderingComponents/SceneDrawList.h"
#include "RenderingComponents/SceneInstances.h"

#include <entt/entt.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

/**
 * \brief The entities with a Mesh, a Material and a WorldTransform, and the MeshCopies, on the GPU, which decides what each
 *  view draws. The components, and HiddenInLayers, are changed only with registry.patch() or registry.replace().
 */
class GpuScene {
public:
    /**
     * \brief Makes the scene with the entities that are there, and from now on follows the registry.
     * \param registry The registry of the scene. It outlives this object.
     * \param device The GPU device. It outlives the scene.
     * \param meshes The store of the meshes. It outlives the scene.
     * \param materials The store of the materials. It outlives the scene.
     */
    GpuScene(entt::registry& registry, GpuDevice& device, const MeshStore& meshes, const MaterialStore& materials);

    ~GpuScene();

    GpuScene(const GpuScene&) = delete("the signals of the registry refer to it");

    GpuScene& operator=(const GpuScene&) = delete("the signals of the registry refer to it");

    GpuScene(GpuScene&&) = delete("the signals of the registry refer to it");

    GpuScene& operator=(GpuScene&&) = delete("the signals of the registry refer to it");

#pragma region Frame

    /**
     * \brief Takes what changed since the last call, and the copies of this frame. To be called once in a frame, before
     *  anything is culled.
     * \param copyingShader The pipeline that writes the copies whose places are on the GPU: RenderShaders::Copying.
     */
    void Update(const GpuPipeline& copyingShader);

    /**
     * \brief Gives a view that has not been used yet since the last Update().
     * \return The number of the view. They are numbered from 0.
     */
    [[nodiscard]] std::size_t AcquireView();

    /**
     * \brief Finds what a layer draws inside a frustum, for a view. No view is bound for drawing any more.
     * \param view The number of the view: one that was acquired, or any other small number.
     * \param frustum The frustum to look in, in the world.
     * \param layer The layer that the view is drawn for. What is hidden in it, by a HiddenInLayers, is left out.
     * \param cullingShader The pipeline that finds it: RenderShaders::Culling.
     */
    void Cull(std::size_t view, const Frustum& frustum, RenderLayer layer, const GpuPipeline& cullingShader);

    /**
     * \brief Makes the next draws be of what the last Cull() of a view found, until the next Cull() of any view.
     * \param view The number of a view that has been culled.
     */
    void BindForDrawing(std::size_t view);

    /**
     * \brief Draws the view that is bound, with the pipeline in use, a batch after the other.
     * \tparam BindTextures A callable that takes a material.
     * \param bindTextures Called before each batch with its material, to bind the textures. The shaders have the rest
     *  of the material already.
     */
    template<std::invocable<const MaterialAsset&> BindTextures>
    void DrawBatches(const BindTextures& bindTextures) const;

    /**
     * \brief Draws what of the view that is bound hides all that is behind it, neither blended nor with holes, with the
     *  pipeline in use, a batch after the other.
     * \tparam BindTextures A callable that takes a material.
     * \param bindTextures Called before each batch with its material, to bind the textures.
     */
    template<std::invocable<const MaterialAsset&> BindTextures>
    void DrawSolid(const BindTextures& bindTextures) const;

    /**
     * \brief Draws what of the view that is bound is blended, with the pipeline in use, a batch after the other.
     * \tparam BindTextures A callable that takes a material.
     * \param bindTextures Called before each batch with its material, to bind the textures.
     */
    template<std::invocable<const MaterialAsset&> BindTextures>
    void DrawBlended(const BindTextures& bindTextures) const;

    /**
     * \brief Draws what of the view that is bound has holes and is not blended, with the pipeline in use, a batch after the
     *  other.
     * \tparam BindTextures A callable that takes a material.
     * \param bindTextures Called before each batch with its material, to bind the textures.
     */
    template<std::invocable<const MaterialAsset&> BindTextures>
    void DrawHoles(const BindTextures& bindTextures) const;

    /**
     * \brief Draws the same as DrawSolid(), with a pipeline that needs no textures: with fewer calls.
     */
    void DrawWithoutHoles() const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Gives what the scene is drawn in: a batch for each material.
     * \return The batches. The blended ones are last, before them the ones with holes, and in each the two-sided ones
     *  after the others, as they were when the batches were made. Valid until the next Update().
     */
    [[nodiscard]] const std::vector<DrawBatch>& GetBatches() const;

    /**
     * \brief Tells whether something in the scene is blended.
     * \return Whether a batch has a blended material.
     */
    [[nodiscard]] bool HasBlended() const;

    /**
     * \brief Tells how many different pairs of a mesh and a material the scene draws.
     * \return The number of pairs, as of the last Update().
     */
    [[nodiscard]] uint32_t GetCommandCount() const;

    /**
     * \brief Tells how many instances the scene draws: the entities, and the copies.
     * \return The number of instances.
     */
    [[nodiscard]] uint32_t GetInstanceCount() const;

    /**
     * \brief Finds the entity of an instance, as the shaders number them.
     * \param index The index of the instance, less than GetInstanceCount().
     * \return The entity, or the one that the copy belongs to. The index is its own until the scene changes.
     */
    [[nodiscard]] entt::entity GetInstanceEntity(uint32_t index) const;

    /**
     * \brief Tells how many entities the last Update() sent to the GPU.
     * \return The number of entities, also of the ones that were sent without a change.
     */
    [[nodiscard]] uint32_t GetUploadedInstanceCount() const;

#pragma endregion

    /**
     * \brief Reads which entities passed the last culling of a view: for tests and debugging. It waits for the GPU.
     * \param view The number of the view.
     * \return The entities, an owner of copies once for each. None if the view has never been culled.
     */
    [[nodiscard]] std::vector<entt::entity> ReadVisibleEntities(std::size_t view) const;

    /**
     * \brief Reads how much of what its layer draws the last culling of a view kept: for debugging. It waits for the GPU.
     * \param view The number of the view.
     * \return The numbers. If the view has never been culled, nothing is kept, and the totals are of every instance.
     */
    [[nodiscard]] CullingCounts ReadCullingCounts(std::size_t view) const;

private:
    // What the culling writes for a view.
    struct View {
        GpuBuffer Commands;
        // The indices of the visible instances, grouped by drawable.
        GpuBuffer VisibleInstances;
        // The bit of the layer of the last culling.
        uint32_t LayerBit{0};
    };

#pragma region Registry signals

    void _onComponentConstructed(entt::registry& registry, entt::entity entity);

    void _onComponentDestroyed(entt::registry& registry, entt::entity entity);

    void _onTransformUpdated(entt::registry& registry, entt::entity entity);

    // Its mesh or its material changed.
    void _onDrawableUpdated(entt::registry& registry, entt::entity entity);

    void _onHiddenLayersChanged(entt::registry& registry, entt::entity entity);

    void _onHiddenLayersDestroyed(entt::registry& registry, entt::entity entity);

#pragma endregion

    void _add(entt::entity entity);

    void _remove(entt::entity entity);

    // For an entity of the scene, or for the meshes of a mesh node. leavingOut: the entity whose HiddenInLayers is being destroyed.
    void _updateHiddenLayers(entt::entity entity, entt::entity leavingOut);

    [[nodiscard]] const MaterialAsset& _getMaterial(const DrawBatch& batch) const;

    // Draws the batches whose material is one of the chosen ones.
    template<std::predicate<const MaterialAsset&> IsDrawn, std::invocable<const MaterialAsset&> BindTextures>
    void _drawBatches(const IsDrawn& isDrawn, const BindTextures& bindTextures) const;

    // Draws commands of the view that is bound: the front of their triangles, or both sides.
    void _drawCommands(uint32_t firstCommand, uint32_t commandCount, bool areTwoSided) const;

    entt::registry& _registry;

    GpuDevice& _device;

    const MeshStore& _meshes;

    const MaterialStore& _materials;

    SceneInstances _instances;

    SceneCopies _copies;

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
    _drawBatches([](const MaterialAsset&) { return true; }, bindTextures);
}

template<std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::DrawSolid(const BindTextures& bindTextures) const {
    _drawBatches([](const MaterialAsset& material) { return !material.IsBlended && !material.HasHoles; }, bindTextures);
}

template<std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::DrawBlended(const BindTextures& bindTextures) const {
    _drawBatches([](const MaterialAsset& material) { return material.IsBlended; }, bindTextures);
}

template<std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::DrawHoles(const BindTextures& bindTextures) const {
    _drawBatches([](const MaterialAsset& material) { return material.HasHoles && !material.IsBlended; }, bindTextures);
}

template<std::predicate<const MaterialAsset&> IsDrawn, std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::_drawBatches(const IsDrawn& isDrawn, const BindTextures& bindTextures) const {
    for (const DrawBatch& batch : GetBatches()) {
        const MaterialAsset& material{_getMaterial(batch)};
        if (isDrawn(material)) {
            bindTextures(material);
            _drawCommands(batch.FirstCommand, batch.CommandCount, material.IsTwoSided);
        }
    }
}
