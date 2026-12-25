#include "GpuScene.h"

#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Transforms/WorldTransform.h"
#include "DataStructures/Plane.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/HiddenLayers.h"
#include "Rendering/SceneData.h"
#include "Resources/InstancedMeshes.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>

namespace {

using VE::Scene::DrawCommand;
using VE::Scene::FindHiddenLayers;

// The block PushConstants of CullInstances.glsl (std140): a vec4 for each plane of the frustum, and the numbers after the six.
struct CullConstants {
    std::array<glm::vec4, 6> Planes{};
    uint32_t InstanceCount{};
    uint32_t LayerBit{};
    uint32_t Phase{};
};

static_assert(sizeof(CullConstants) == 108 && offsetof(CullConstants, InstanceCount) == 96 && offsetof(CullConstants, Phase) == 104);

// Makes room for some instances of each drawable, or for all of them.
void Reserve(CulledInstances& culled, const uint32_t commandCount, const uint32_t instanceCount) {
    culled.Commands.Reserve(commandCount * sizeof(DrawCommand));
    culled.Instances.Reserve(instanceCount * sizeof(uint32_t));
}

}

GpuScene::GpuScene(entt::registry& registry, GpuDevice& device, const MeshStore& meshes, const MaterialStore& materials)
    : _registry{registry}, _device{device}, _meshes{meshes}, _materials{materials}, _instances{device}, _instancedMeshes{device}, _drawList{device}, _views{device} {
    _registry.on_construct<Mesh>().connect<&GpuScene::_onComponentConstructed>(this);
    _registry.on_construct<Material>().connect<&GpuScene::_onComponentConstructed>(this);
    _registry.on_construct<WorldTransform>().connect<&GpuScene::_onComponentConstructed>(this);
    _registry.on_update<Mesh>().connect<&GpuScene::_onDrawableUpdated>(this);
    _registry.on_update<Material>().connect<&GpuScene::_onDrawableUpdated>(this);
    _registry.on_update<WorldTransform>().connect<&GpuScene::_onTransformUpdated>(this);
    _registry.on_destroy<Mesh>().connect<&GpuScene::_onComponentDestroyed>(this);
    _registry.on_destroy<Material>().connect<&GpuScene::_onComponentDestroyed>(this);
    _registry.on_destroy<WorldTransform>().connect<&GpuScene::_onComponentDestroyed>(this);
    _registry.on_construct<HiddenInLayers>().connect<&GpuScene::_onHiddenLayersChanged>(this);
    _registry.on_update<HiddenInLayers>().connect<&GpuScene::_onHiddenLayersChanged>(this);
    _registry.on_destroy<HiddenInLayers>().connect<&GpuScene::_onHiddenLayersDestroyed>(this);

    for (const auto entity : _registry.view<const Mesh, const Material, const WorldTransform>()) {
        _add(entity);
    }
}

GpuScene::~GpuScene() {
    _registry.on_construct<Mesh>().disconnect(this);
    _registry.on_construct<Material>().disconnect(this);
    _registry.on_construct<WorldTransform>().disconnect(this);
    _registry.on_update<Mesh>().disconnect(this);
    _registry.on_update<Material>().disconnect(this);
    _registry.on_update<WorldTransform>().disconnect(this);
    _registry.on_destroy<Mesh>().disconnect(this);
    _registry.on_destroy<Material>().disconnect(this);
    _registry.on_destroy<WorldTransform>().disconnect(this);
    _registry.on_construct<HiddenInLayers>().disconnect(this);
    _registry.on_update<HiddenInLayers>().disconnect(this);
    _registry.on_destroy<HiddenInLayers>().disconnect(this);
}

#pragma region Frame

void GpuScene::Update(const GpuPipeline& instancingPipeline) {
    _views.FreeAll();
    const auto* const found{_registry.ctx().find<const InstancedMeshes>()};
    const InstancedMeshes none{};
    const auto& instanced{found ? *found : none};
    if (_instancedMeshes.Take(instanced, _registry, _drawables)) {
        _drawList.MarkStale();
    }
    _instances.Upload(_registry, _instancedMeshes.GetCount());
    _instancedMeshes.Write(instanced, _instances.GetBuffer(), _instances.GetCount(), instancingPipeline);
    _drawList.Update(_drawables.GetAll(), _meshes, _materials);
}

std::size_t GpuScene::PrepareView(const Handle<Framebuffer> output) {
    return _views.Prepare(output);
}

std::size_t GpuScene::AcquireView() {
    return _views.Acquire();
}

void GpuScene::Cull(const std::size_t view, const Frustum& frustum, const RenderLayer layer, const GpuPipeline& cullingPipeline) {
    auto& culled{_views.BeginCulling(view, layer)};
    if (GetCommandCount() == 0) {
        return;
    }
    Reserve(culled.Visible, GetCommandCount(), GetInstanceCount());
    _resetCommands(culled.Visible);
    culled.KnowsHidden = false;
    _dispatchCulling(culled, culled.Visibility, frustum, VE::Scene::SinglePhase, cullingPipeline);
}

void GpuScene::CullEarly(const std::size_t view, const Frustum& frustum, const RenderLayer layer, const GpuPipeline& cullingPipeline) {
    auto& culled{_views.BeginCulling(view, layer)};
    if (GetCommandCount() == 0) {
        return;
    }
    Reserve(culled.Visible, GetCommandCount(), GetInstanceCount());
    if (const auto bytes{GetInstanceCount() * sizeof(uint32_t)}; culled.Visibility.GetBytes() < bytes) {
        // With more instances than ever nothing is known of them, nor of the others any more: the late phase finds them all.
        culled.Visibility.Reserve(bytes);
        _device.GetCommands().Clear(culled.Visibility, 0, culled.Visibility.GetBytes(), 0);
    }
    _resetCommands(culled.Visible);
    _dispatchCulling(culled, culled.Visibility, frustum, VE::Scene::EarlyPhase, cullingPipeline);
}

void GpuScene::CullLate(const std::size_t view, const Frustum& frustum, const RenderLayer layer, const GpuImage& depthPyramid, const GpuPipeline& cullingPipeline) {
    auto& culled{_views.BeginCulling(view, layer)};
    if (GetCommandCount() == 0) {
        return;
    }
    Reserve(culled.Late, GetCommandCount(), GetInstanceCount());
    _resetCommands(culled.Late);
    auto& commands{_device.GetCommands()};
    commands.BindTexture(VE::Bindings::DepthPyramidBinding, depthPyramid, _device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest}));
    culled.KnowsHidden = true;
    _dispatchCulling(culled, culled.Visibility, frustum, VE::Scene::LatePhase, cullingPipeline);
    commands.UnbindTexture(VE::Bindings::DepthPyramidBinding);
}

void GpuScene::CullAsShown(const std::size_t view, const std::size_t shownView, const Frustum& frustum, const RenderLayer layer, const GpuPipeline& cullingPipeline) {
    auto& culled{_views.BeginCulling(view, layer)};
    const auto* const shown{_views.Find(shownView)};
    if (GetCommandCount() == 0 || !shown || !shown->KnowsHidden) {
        Cull(view, frustum, layer, cullingPipeline);
        return;
    }
    Reserve(culled.Visible, GetCommandCount(), GetInstanceCount());
    _resetCommands(culled.Visible);
    // As the early phase of that view would, now that its late one is done.
    _dispatchCulling(culled, shown->Visibility, frustum, VE::Scene::EarlyPhase, cullingPipeline);
}

void GpuScene::BindForDrawing(const std::size_t view, const CulledPart part) {
    const auto& drawn{_views.BeginDrawing(view, part)};
    auto& commands{_device.GetCommands()};
    // The order of VE::Mesh::VertexFormats.
    commands.BindVertexBuffer(0, _meshes.GetPositionBuffer());
    commands.BindVertexBuffer(1, _meshes.GetTextureCoordBuffer());
    commands.BindVertexBuffer(2, _meshes.GetNormalBuffer());
    commands.BindIndexBuffer(_meshes.GetIndexBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneInstanceBinding, _instances.GetBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneVisibleInstanceBinding, drawn.Instances);
    commands.BindStorageBuffer(VE::Bindings::SceneDrawableInfoBinding, _drawList.GetDrawableInfoBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneMaterialBinding, _drawList.GetMaterialBuffer());
}

void GpuScene::DrawOpaqueWithoutMaterials() const {
    // The batches that follow each other and show the same sides are drawn together. A material may have changed since the batches were
    // put in order: then there are more draw calls, not wrong ones.
    uint32_t firstCommand{0};
    uint32_t commandCount{0};
    bool areTwoSided{false};
    for (const DrawBatch& batch : GetBatches()) {
        const MaterialAsset& material{_getMaterial(batch)};
        const bool isDrawn{material.GetAlphaMode() == AlphaMode::Opaque};
        const bool goesOn{isDrawn && material.IsTwoSided == areTwoSided && batch.FirstCommand == firstCommand + commandCount};
        if (!goesOn) {
            _drawCommands(firstCommand, commandCount, areTwoSided);
            firstCommand = batch.FirstCommand;
            commandCount = 0;
            areTwoSided = material.IsTwoSided;
        }
        commandCount += isDrawn ? batch.CommandCount : 0;
    }
    _drawCommands(firstCommand, commandCount, areTwoSided);
}

#pragma endregion

#pragma region Getters

const std::vector<DrawBatch>& GpuScene::GetBatches() const {
    return _drawList.GetBatches();
}

bool GpuScene::Has(const AlphaMode mode) const {
    return std::ranges::any_of(GetBatches(), [&](const DrawBatch& batch) { return _getMaterial(batch).GetAlphaMode() == mode; });
}

uint32_t GpuScene::GetCommandCount() const {
    return _drawList.GetCommandCount();
}

uint32_t GpuScene::GetInstanceCount() const {
    return _instances.GetCount() + _instancedMeshes.GetCount();
}

entt::entity GpuScene::GetInstanceEntity(const uint32_t index) const {
    const auto entityCount{_instances.GetCount()};
    return index < entityCount ? _instances.GetEntity(index) : _instancedMeshes.FindOwner(index - entityCount);
}

uint32_t GpuScene::GetUploadedInstanceCount() const {
    return _instances.GetUploadedCount();
}

#pragma endregion

std::vector<entt::entity> GpuScene::ReadVisibleEntities(const std::size_t view) const {
    const auto* const culled{_views.Find(view)};
    if (!culled || GetCommandCount() == 0) {
        return {};
    }
    std::vector<DrawCommand> commands(GetCommandCount());
    std::vector<uint32_t> visibleInstances(GetInstanceCount());
    culled->Visible.Commands.Read(0, commands);
    culled->Visible.Instances.Read(0, visibleInstances);

    std::vector<entt::entity> entities{};
    for (const DrawCommand& command : commands) {
        for (uint32_t i{0}; i < command.InstanceCount; ++i) {
            entities.push_back(GetInstanceEntity(visibleInstances[command.BaseInstance + i]));
        }
    }
    return entities;
}

CullingCounts GpuScene::ReadCullingCounts(const std::size_t view) const {
    CullingCounts counts{};
    const auto* const culled{_views.Find(view)};
    const uint32_t layerBit{culled ? culled->LayerBit : 0};
    const auto count{[&](const uint32_t drawableID, const uint32_t hiddenLayers, const uint32_t instanceCount) {
        const DrawCommand* const command{_drawList.FindCommand(drawableID)};
        if (command && (hiddenLayers & layerBit) == 0) {
            counts.Instances += instanceCount;
            counts.Triangles += uint64_t{command->IndexCount / 3} * instanceCount;
        }
    }};
    for (const auto& instance : _instances.GetAll()) {
        count(instance.DrawableID, instance.HiddenLayers, 1);
    }
    for (const auto& drawn : _instancedMeshes.GetAll()) {
        count(drawn.DrawableID, drawn.HiddenLayers, drawn.Count);
    }
    if (!culled || GetCommandCount() == 0) {
        return counts;
    }
    std::vector<DrawCommand> commands(GetCommandCount());
    culled->Visible.Commands.Read(0, commands);
    for (const DrawCommand& command : commands) {
        counts.KeptInstances += command.InstanceCount;
        counts.KeptTriangles += uint64_t{command.IndexCount / 3} * command.InstanceCount;
    }
    return counts;
}

#pragma region Registry signals

void GpuScene::_onComponentConstructed(entt::registry& registry, const entt::entity entity) {
    if (registry.all_of<Mesh, Material, WorldTransform>(entity) && !_instances.Contains(entity)) {
        _add(entity);
    }
}

void GpuScene::_onComponentDestroyed(entt::registry&, const entt::entity entity) {
    if (_instances.Contains(entity)) {
        _remove(entity);
    }
}

void GpuScene::_onTransformUpdated(entt::registry&, const entt::entity entity) {
    if (_instances.Contains(entity)) {
        _instances.MarkDirty(entity);
    }
}

void GpuScene::_onDrawableUpdated(entt::registry&, const entt::entity entity) {
    if (_instances.Contains(entity)) {
        _remove(entity);
        _add(entity);
    }
}

void GpuScene::_onHiddenLayersChanged(entt::registry&, const entt::entity entity) {
    _updateHiddenLayers(entity, entt::null);
}

void GpuScene::_onHiddenLayersDestroyed(entt::registry&, const entt::entity entity) {
    // Still there while its signal is sent.
    _updateHiddenLayers(entity, entity);
}

#pragma endregion

void GpuScene::_add(const entt::entity entity) {
    _instances.Add(entity, _drawables.AddInstances({.Mesh = _registry.get<const Mesh>(entity).Value, .Material = _registry.get<const Material>(entity).Value}, 1),
                   FindHiddenLayers(_registry, entity));
    _drawList.MarkStale();
}

void GpuScene::_remove(const entt::entity entity) {
    _drawables.RemoveInstances(_instances.Remove(entity), 1);
    _drawList.MarkStale();
}

void GpuScene::_updateHiddenLayers(const entt::entity entity, const entt::entity leavingOut) {
    const auto update{[&](const entt::entity meshEntity) {
        if (_instances.Contains(meshEntity)) {
            _instances.SetHiddenLayers(meshEntity, FindHiddenLayers(_registry, meshEntity, leavingOut));
        }
    }};
    update(entity);
    if (const auto* const node{_registry.try_get<const MeshNode>(entity)}) {
        std::ranges::for_each(node->Meshes, update);
    }
}

const MaterialAsset& GpuScene::_getMaterial(const DrawBatch& batch) const {
    // Not null: there is no batch for a material that has been released.
    const MaterialAsset* const material{_materials.Get(batch.Material)};
    assert(material);
    return *material;
}

void GpuScene::_resetCommands(const CulledInstances& culled) const {
    // The previous frame may still be using the buffer: the commands wait for it by themselves.
    _device.GetCommands().Copy(_drawList.GetCommandTemplateBuffer(), 0, culled.Commands, 0, GetCommandCount() * sizeof(DrawCommand));
}

void GpuScene::_dispatchCulling(const CulledView& view, const GpuBuffer& visibility, const Frustum& frustum, const uint32_t phase,
                                const GpuPipeline& cullingPipeline) const {
    auto& commands{_device.GetCommands()};
    commands.Use(cullingPipeline);
    CullConstants constants{.InstanceCount = GetInstanceCount(), .LayerBit = view.LayerBit, .Phase = phase};
    std::ranges::transform(frustum.Planes, constants.Planes.begin(), [](const Plane& plane) { return glm::vec4{plane.Normal, plane.Distance}; });
    commands.SetPushConstants(constants);

    commands.BindStorageBuffer(VE::Bindings::SceneInstanceBinding, _instances.GetBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneDrawableInfoBinding, _drawList.GetDrawableInfoBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneMeshBoundsBinding, _meshes.GetBoundsBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneVisibleInstanceBinding, view.Visible.Instances);
    commands.BindStorageBuffer(VE::Bindings::SceneCommandBinding, view.Visible.Commands);
    commands.BindStorageBuffer(VE::Bindings::SceneVisibilityBinding, visibility);
    commands.BindStorageBuffer(VE::Bindings::SceneLateInstanceBinding, view.Late.Instances);
    commands.BindStorageBuffer(VE::Bindings::SceneLateCommandBinding, view.Late.Commands);
    commands.DispatchFor(GetInstanceCount());
}

void GpuScene::_drawCommands(const uint32_t firstCommand, const uint32_t commandCount, const bool areTwoSided) const {
    if (commandCount == 0) {
        return;
    }
    auto& commands{_device.GetCommands()};
    // The back faces are culled everywhere else.
    if (areTwoSided) {
        commands.SetCullBackFaces(false);
    }
    commands.DrawIndexedIndirect(_views.GetDrawn().Commands, firstCommand * sizeof(DrawCommand), commandCount);
    if (areTwoSided) {
        commands.SetCullBackFaces(true);
    }
}
