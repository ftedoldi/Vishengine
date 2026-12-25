#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "Components/RenderingComponents.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Rendering/CullingCounts.h"
#include "Rendering/SceneInstancedMeshes.h"
#include "Rendering/SceneDrawables.h"
#include "Rendering/SceneDrawList.h"
#include "Rendering/SceneInstances.h"
#include "Rendering/SceneViews.h"

#include <entt/entt.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * \brief The entities with a Mesh, a Material and a WorldTransform, and the InstancedMeshes, on the GPU, which decides
 *  what each view draws. The components, and HiddenInLayers, are changed only with registry.patch() or registry.replace().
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
     * \brief Takes what changed since the last call, and the InstancedMeshes of this frame. To be called once in a
     *  frame, before anything is culled.
     * \param instancingPipeline The pipeline that writes the instances whose positions are on the GPU:
     *  PipelineSet::Instancing.
     */
    void Update(const GpuPipeline& instancingPipeline);

    /**
     * \brief Gives the view that is shown in a framebuffer, which is the same in every frame.
     * \param output The handle to the framebuffer.
     * \return The number of the view.
     */
    [[nodiscard]] std::size_t PrepareView(Handle<Framebuffer> output);

    /**
     * \brief Gives a view for something that is done once, until the next Update().
     * \return The number of the view, which nobody else has.
     */
    [[nodiscard]] std::size_t AcquireView();

    /**
     * \brief Finds what a layer draws inside a frustum, for a view. No view is bound for drawing any more.
     * \param view The number of the view: one that was acquired, or any other small number.
     * \param frustum The frustum to look in, in the world.
     * \param layer The layer that the view is drawn for. What is hidden in it, by a HiddenInLayers, is left out.
     * \param cullingPipeline The pipeline that finds it: PipelineSet::Culling.
     */
    void Cull(std::size_t view, const Frustum& frustum, RenderLayer layer, const GpuPipeline& cullingPipeline);

    /**
     * \brief Finds what of a layer was visible in the last frame of a view and is still in its frustum: the first of two
     *  phases. No view is bound for drawing any more.
     * \param view The number of the view, which was given by PrepareView().
     * \param frustum The frustum to look in, in the world.
     * \param layer The layer that the view is drawn for.
     * \param cullingPipeline The pipeline that finds it: PipelineSet::Culling.
     */
    void CullEarly(std::size_t view, const Frustum& frustum, RenderLayer layer, const GpuPipeline& cullingPipeline);

    /**
     * \brief Finds what else of a layer is visible, now that the depths of the first phase are drawn: the second of two. The
     *  camera that is set (CameraBuffer) is the one of the view.
     * \param view The number of the view, after CullEarly().
     * \param frustum The same frustum.
     * \param layer The same layer.
     * \param depthPyramid The pyramid of the depths of the view: see DepthPyramids.
     * \param cullingPipeline The pipeline that finds it: PipelineSet::Culling.
     */
    void CullLate(std::size_t view, const Frustum& frustum, RenderLayer layer, const GpuImage& depthPyramid, const GpuPipeline& cullingPipeline);

    /**
     * \brief Finds what of a layer another view shows, as its last culling found: to look at it from somewhere else. No view
     *  is bound for drawing any more.
     * \param view The number of the view that gets it.
     * \param shownView The number of the view that is looked at.
     * \param frustum The frustum of the view that is looked at, in the world.
     * \param layer The layer. What is hidden in it, by a HiddenInLayers, is left out.
     * \param cullingPipeline The pipeline that finds it: PipelineSet::Culling.
     */
    void CullAsShown(std::size_t view, std::size_t shownView, const Frustum& frustum, RenderLayer layer, const GpuPipeline& cullingPipeline);

    /**
     * \brief Makes the next draws be of what the last culling of a view found, until the next culling of any view.
     * \param view The number of a view that has been culled.
     * \param part All of it, or only what the late phase found.
     */
    void BindForDrawing(std::size_t view, CulledPart part = CulledPart::Visible);

    /**
     * \brief Draws all of the view that is bound, with the pipeline in use, a batch after the other.
     * \tparam BindTextures A callable that takes a material.
     * \param bindTextures Called before each batch with its material, to bind the textures. The shaders have the rest
     *  of the material already.
     */
    template<std::invocable<const MaterialAsset&> BindTextures>
    void DrawBatches(const BindTextures& bindTextures) const;

    /**
     * \brief Draws only the surfaces with an alpha mode of the view that is bound, as the other DrawBatches().
     * \tparam BindTextures A callable that takes a material.
     * \param mode The alpha mode of the surfaces to draw.
     * \param bindTextures Called before each batch with its material, to bind the textures.
     */
    template<std::invocable<const MaterialAsset&> BindTextures>
    void DrawBatches(AlphaMode mode, const BindTextures& bindTextures) const;

    /**
     * \brief Draws the opaque surfaces of the view that is bound, with a pipeline that needs nothing of their materials: with
     *  fewer calls than DrawBatches().
     */
    void DrawOpaqueWithoutMaterials() const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Gives what the scene is drawn in: a batch for each material.
     * \return The batches, in the order of AlphaMode, and in each mode the two-sided ones after the others, as they were
     *  when the batches were made. Valid until the next Update().
     */
    [[nodiscard]] const std::vector<DrawBatch>& GetBatches() const;

    /**
     * \brief Tells whether the scene has surfaces with an alpha mode.
     * \param mode The alpha mode.
     * \return Whether a batch has a material with it.
     */
    [[nodiscard]] bool Has(AlphaMode mode) const;

    /**
     * \brief Tells how many different pairs of a mesh and a material the scene draws.
     * \return The number of pairs, as of the last Update().
     */
    [[nodiscard]] uint32_t GetCommandCount() const;

    /**
     * \brief Tells how many instances the scene draws: the entities, and the ones of InstancedMeshes.
     * \return The number of instances.
     */
    [[nodiscard]] uint32_t GetInstanceCount() const;

    /**
     * \brief Finds the entity of an instance, as the shaders number them.
     * \param index The index of the instance, less than GetInstanceCount().
     * \return The entity, or the one that the instance belongs to. The index is its own until the scene changes.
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
     * \return The entities, the owner of an InstancedMesh once for each of its instances. None if the view has never been
     *  culled.
     */
    [[nodiscard]] std::vector<entt::entity> ReadVisibleEntities(std::size_t view) const;

    /**
     * \brief Reads how much of what its layer draws the last culling of a view kept: for debugging. It waits for the GPU.
     * \param view The number of the view.
     * \return The numbers. If the view has never been culled, nothing is kept, and the totals are of every instance.
     */
    [[nodiscard]] CullingCounts ReadCullingCounts(std::size_t view) const;

private:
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

    template<std::invocable<const MaterialAsset&> BindTextures>
    void _drawBatch(const DrawBatch& batch, const BindTextures& bindTextures) const;

    // The commands of a view with no instances: the culling counts them.
    void _resetCommands(const CulledInstances& culled) const;

    // Runs the culling shader on every instance, with the buffers of a view. visibility: what was visible, of that view or of another.
    void _dispatchCulling(const CulledView& view, const GpuBuffer& visibility, const Frustum& frustum, uint32_t phase, const GpuPipeline& cullingPipeline) const;

    // Draws commands of the view that is bound: the front of their triangles, or both sides.
    void _drawCommands(uint32_t firstCommand, uint32_t commandCount, bool areTwoSided) const;

    entt::registry& _registry;

    GpuDevice& _device;

    const MeshStore& _meshes;

    const MaterialStore& _materials;

    SceneInstances _instances;

    SceneInstancedMeshes _instancedMeshes;

    SceneDrawables _drawables{};

    SceneDrawList _drawList;

    SceneViews _views;
};

template<std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::DrawBatches(const BindTextures& bindTextures) const {
    for (const DrawBatch& batch : GetBatches()) {
        _drawBatch(batch, bindTextures);
    }
}

template<std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::DrawBatches(const AlphaMode mode, const BindTextures& bindTextures) const {
    for (const DrawBatch& batch : GetBatches()) {
        if (_getMaterial(batch).GetAlphaMode() == mode) {
            _drawBatch(batch, bindTextures);
        }
    }
}

template<std::invocable<const MaterialAsset&> BindTextures>
void GpuScene::_drawBatch(const DrawBatch& batch, const BindTextures& bindTextures) const {
    const MaterialAsset& material{_getMaterial(batch)};
    bindTextures(material);
    _drawCommands(batch.FirstCommand, batch.CommandCount, material.IsTwoSided);
}
