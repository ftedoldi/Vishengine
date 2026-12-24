#include "GpuScene.h"

#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Transforms/WorldTransform.h"
#include "DataStructures/Plane.h"
#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/HiddenLayers.h"
#include "RenderingComponents/SceneData.h"
#include "Resources/MeshCopies.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <utility>

namespace {

using VE::Scene::DrawCommand;
using VE::Scene::FindHiddenLayers;

// The block PushConstants of CullInstances.glsl (std140): a vec4 for each plane of the frustum, and the numbers after the six.
struct CullConstants {
    std::array<glm::vec4, 6> Planes{};
    uint32_t InstanceCount{};
    uint32_t LayerBit{};
};

static_assert(sizeof(CullConstants) == 104 && offsetof(CullConstants, InstanceCount) == 96 && offsetof(CullConstants, LayerBit) == 100);

}

GpuScene::GpuScene(entt::registry& registry, GpuDevice& device, const MeshStore& meshes, const MaterialStore& materials)
    : _registry{registry}, _device{device}, _meshes{meshes}, _materials{materials}, _instances{device}, _copies{device}, _drawList{device} {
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

void GpuScene::Update(const GpuPipeline& copyingShader) {
    _acquiredViewCount = 0;
    const auto* const foundCopies{_registry.ctx().find<const MeshCopies>()};
    const MeshCopies noCopies{};
    const auto& copies{foundCopies ? *foundCopies : noCopies};
    const auto areOtherCopies{_copies.Take(copies, _registry, _drawables)};
    _isDrawListStale = _isDrawListStale || areOtherCopies;
    _instances.Upload(_registry, _copies.GetCount());
    _copies.Write(copies, _instances.GetBuffer(), _instances.GetCount(), copyingShader);

    const uint32_t meshBoundsVersion{std::exchange(_meshBoundsVersion, _meshes.GetBoundsVersion())};
    const uint32_t materialVersion{std::exchange(_materialVersion, _materials.GetVersion())};
    if (std::exchange(_isDrawListStale, false)) {
        _drawList.Rebuild(_drawables.GetAll(), _meshes, _materials);
        return;
    }
    // A cloth changes shape at every frame.
    if (meshBoundsVersion != _meshBoundsVersion) {
        _drawList.UpdateBounds(_drawables.GetAll(), _meshes);
    }
    if (materialVersion != _materialVersion) {
        _drawList.UpdateMaterials(_materials);
    }
}

std::size_t GpuScene::AcquireView() {
    return _acquiredViewCount++;
}

void GpuScene::Cull(const std::size_t view, const Frustum& frustum, const RenderLayer layer, const GpuPipeline& cullingShader) {
    while (_views.size() <= view) {
        _views.push_back({.Commands = GpuBuffer{_device, GpuBufferUsage::Storage | GpuBufferUsage::Indirect},
                          .VisibleInstances = GpuBuffer{_device, GpuBufferUsage::Storage}});
    }
    _boundView.reset();
    if (GetCommandCount() == 0) {
        return;
    }
    auto& [viewCommands, visibleInstances, layerBit]{_views[view]};
    layerBit = uint32_t{1} << std::to_underlying(layer);
    const std::size_t commandBytes{GetCommandCount() * sizeof(DrawCommand)};
    viewCommands.Reserve(commandBytes);
    visibleInstances.Reserve(GetInstanceCount() * sizeof(uint32_t));

    // The previous frame may still be using the buffers of the view: the commands wait for it by themselves.
    auto& commands{_device.GetCommands()};
    commands.Copy(_drawList.GetCommandTemplateBuffer(), 0, viewCommands, 0, commandBytes);

    commands.Use(cullingShader);
    CullConstants constants{.InstanceCount = GetInstanceCount(), .LayerBit = layerBit};
    std::ranges::transform(frustum.Planes, constants.Planes.begin(), [](const Plane& plane) { return glm::vec4{plane.Normal, plane.Distance}; });
    commands.SetPushConstants(constants);

    commands.BindStorageBuffer(VE::Bindings::SceneInstanceBinding, _instances.GetBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneVisibleInstanceBinding, visibleInstances);
    commands.BindStorageBuffer(VE::Bindings::SceneDrawableInfoBinding, _drawList.GetDrawableInfoBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneCommandBinding, viewCommands);
    commands.DispatchFor(GetInstanceCount());
}

void GpuScene::BindForDrawing(const std::size_t view) {
    assert(view < _views.size());
    _boundView = view;
    auto& commands{_device.GetCommands()};
    // The order of VE::Mesh::VertexFormats.
    commands.BindVertexBuffer(0, _meshes.GetPositionBuffer());
    commands.BindVertexBuffer(1, _meshes.GetTextureCoordBuffer());
    commands.BindVertexBuffer(2, _meshes.GetNormalBuffer());
    commands.BindIndexBuffer(_meshes.GetIndexBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneInstanceBinding, _instances.GetBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneVisibleInstanceBinding, _views[view].VisibleInstances);
    commands.BindStorageBuffer(VE::Bindings::SceneDrawableInfoBinding, _drawList.GetDrawableInfoBuffer());
    commands.BindStorageBuffer(VE::Bindings::SceneMaterialBinding, _drawList.GetMaterialBuffer());
}

void GpuScene::DrawSolidWithoutMaterials() const {
    // The batches that follow each other and show the same sides are drawn together. A material may have changed since the batches were
    // put in order: then there are more draw calls, not wrong ones.
    uint32_t firstCommand{0};
    uint32_t commandCount{0};
    bool areTwoSided{false};
    for (const DrawBatch& batch : GetBatches()) {
        const MaterialAsset& material{_getMaterial(batch)};
        const bool isDrawn{material.GetSurfaceKind() == SurfaceKind::Solid};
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

bool GpuScene::Has(const SurfaceKind kind) const {
    return std::ranges::any_of(GetBatches(), [&](const DrawBatch& batch) { return _getMaterial(batch).GetSurfaceKind() == kind; });
}

uint32_t GpuScene::GetCommandCount() const {
    return _drawList.GetCommandCount();
}

uint32_t GpuScene::GetInstanceCount() const {
    return _instances.GetCount() + _copies.GetCount();
}

entt::entity GpuScene::GetInstanceEntity(const uint32_t index) const {
    const auto entityCount{_instances.GetCount()};
    return index < entityCount ? _instances.GetEntity(index) : _copies.FindOwner(index - entityCount);
}

uint32_t GpuScene::GetUploadedInstanceCount() const {
    return _instances.GetUploadedCount();
}

#pragma endregion

std::vector<entt::entity> GpuScene::ReadVisibleEntities(const std::size_t view) const {
    if (view >= _views.size() || GetCommandCount() == 0) {
        return {};
    }
    std::vector<DrawCommand> commands(GetCommandCount());
    std::vector<uint32_t> visibleInstances(GetInstanceCount());
    _views[view].Commands.Read(0, commands);
    _views[view].VisibleInstances.Read(0, visibleInstances);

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
    const uint32_t layerBit{view < _views.size() ? _views[view].LayerBit : 0};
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
    for (const auto& drawn : _copies.GetAll()) {
        count(drawn.DrawableID, drawn.HiddenLayers, drawn.Count);
    }
    if (view >= _views.size() || GetCommandCount() == 0) {
        return counts;
    }
    std::vector<DrawCommand> commands(GetCommandCount());
    _views[view].Commands.Read(0, commands);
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
    _isDrawListStale = true;
}

void GpuScene::_remove(const entt::entity entity) {
    _drawables.RemoveInstances(_instances.Remove(entity), 1);
    _isDrawListStale = true;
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

void GpuScene::_drawCommands(const uint32_t firstCommand, const uint32_t commandCount, const bool areTwoSided) const {
    if (commandCount == 0) {
        return;
    }
    assert(_boundView && "BindForDrawing() comes after the last Cull()");
    auto& commands{_device.GetCommands()};
    // The back faces are culled everywhere else.
    if (areTwoSided) {
        commands.SetCullBackFaces(false);
    }
    commands.DrawIndexedIndirect(_views[*_boundView].Commands, firstCommand * sizeof(DrawCommand), commandCount);
    if (areTwoSided) {
        commands.SetCullBackFaces(true);
    }
}
