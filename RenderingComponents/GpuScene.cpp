#include "GpuScene.h"

#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Transforms/WorldTransform.h"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <map>
#include <ranges>

namespace {

// Bindings of the shader storage buffers, see the shaders.
constexpr GLuint InstanceBinding{0};
constexpr GLuint VisibleInstanceBinding{1};
constexpr GLuint DrawableInfoBinding{2};
constexpr GLuint CommandBinding{3};
constexpr GLuint MaterialBinding{4};

constexpr uint32_t CullingGroupSize{64};

// Elements: a vector, a span, an array.
template<std::ranges::contiguous_range Elements>
    requires std::ranges::sized_range<Elements>
void SetBufferData(const GLuint buffer, const Elements& elements) {
    constexpr auto elementSize{sizeof(std::ranges::range_value_t<Elements>)};
    glNamedBufferData(buffer, static_cast<GLsizeiptr>(std::ranges::size(elements) * elementSize), std::ranges::data(elements), GL_DYNAMIC_DRAW);
}

// Makes room for count elements, and returns the capacity that buffer has afterwards. Capacities grow geometrically,
// so that adding objects one by one does not reallocate every time.
[[nodiscard]] std::size_t EnsureCapacity(const GLuint buffer, const std::size_t capacity, const std::size_t count, const std::size_t elementSize) {
    if (count <= capacity) {
        return capacity;
    }
    const auto grownCapacity{std::max(count, capacity * 2)};
    glNamedBufferData(buffer, static_cast<GLsizeiptr>(grownCapacity * elementSize), nullptr, GL_DYNAMIC_DRAW);
    return grownCapacity;
}

}

// The structures below have the same layout in the shaders (std430).
struct GpuScene::InstanceData {
    glm::vec4 WorldPositionAndScale{};
    glm::vec4 WorldRotation{};
    uint32_t DrawableID{};
    // A bit for each RenderLayer that does not draw it.
    uint32_t HiddenLayers{};
    std::array<uint32_t, 2> Padding{};
};

// A mesh with a material: it is drawn by one command.
struct GpuScene::DrawableInfo {
    // Local space bounds of the mesh.
    glm::vec4 BoundsCenter{};
    glm::vec4 BoundsExtent{};
    // NoCommand when there is nothing to draw.
    uint32_t CommandIndex{NoCommand};
    // Where the visible instances of the drawable are listed.
    uint32_t BaseInstance{};
    // In _materialBuffer: the place of its batch.
    uint32_t MaterialIndex{};
    uint32_t Padding{};
};

// What the shaders read of a material: its textures are bound apart.
struct GpuScene::MaterialData {
    glm::vec4 DiffuseColor{};
    glm::vec3 SpecularColor{};
    uint32_t HasTextureDiffuse{};
    uint32_t HasTextureSpecular{};
    std::array<uint32_t, 3> Padding{};
};

// Layout required by glMultiDrawElementsIndirect.
struct GpuScene::DrawCommand {
    uint32_t IndexCount{};
    uint32_t InstanceCount{};
    uint32_t FirstIndex{};
    int32_t BaseVertex{};
    uint32_t BaseInstance{};
};

struct GpuScene::View {
    GlBuffer CommandBuffer{GlBuffer::Create()};
    std::size_t CommandCapacity{};
    // Indices of the visible instances, grouped by drawable.
    GlBuffer VisibleInstanceBuffer{GlBuffer::Create()};
    std::size_t VisibleInstanceCapacity{};
    // Of the layer of the last culling, for its counts: all of them before it.
    uint32_t LayerBit{};
};

struct GpuScene::Drawable {
    DrawableKey Key{};
    // 0 when the ID is free.
    uint32_t InstanceCount{0};
};

GpuScene::GpuScene(entt::registry& registry, const MeshStore& meshes, const MaterialStore& materials)
    : _registry{registry}, _meshes{meshes}, _materials{materials} {
    // Here: out of the class, its private types cannot be named.
    static_assert(sizeof(InstanceData) == 48 && alignof(InstanceData) == 4, "InstanceData must match its std430 layout in the shaders");
    static_assert(sizeof(DrawableInfo) == 48 && alignof(DrawableInfo) == 4, "DrawableInfo must match its std430 layout in the shaders");
    static_assert(sizeof(DrawCommand) == 20, "DrawCommand must be the five integers of glMultiDrawElementsIndirect");
    static_assert(sizeof(MaterialData) == 48 && alignof(MaterialData) == 4, "MaterialData must match its std430 layout in the shaders");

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

void GpuScene::Update() {
    _acquiredViewCount = 0;
    _updateInstances();
    const auto meshBoundsVersion{_meshes.GetBoundsVersion()};
    const auto materialVersion{_materials.GetVersion()};
    if (_areCommandsDirty) {
        _updateCommands();
        _updateMaterials();
    } else {
        if (meshBoundsVersion != _meshBoundsVersion) {
            _updateBounds();
        }
        if (materialVersion != _materialVersion) {
            _updateMaterials();
        }
    }
    _meshBoundsVersion = meshBoundsVersion;
    _materialVersion = materialVersion;
}

std::size_t GpuScene::AcquireView() {
    return _acquiredViewCount++;
}

void GpuScene::Cull(const std::size_t view, const Frustum& frustum, const RenderLayer layer, const Shader& cullingShader) {
    while (_views.size() <= view) {
        _views.emplace_back();
    }
    if (_commands.empty()) {
        return;
    }

    const auto layerBit{uint32_t{1} << std::to_underlying(layer)};
    _views[view].LayerBit = layerBit;
    auto& [commandBuffer, commandCapacity, visibleInstanceBuffer, visibleInstanceCapacity, _]{_views[view]};
    commandCapacity = EnsureCapacity(commandBuffer.GetId(), commandCapacity, _commands.size(), sizeof(DrawCommand));
    visibleInstanceCapacity = EnsureCapacity(visibleInstanceBuffer.GetId(), visibleInstanceCapacity, _instances.size(), sizeof(uint32_t));

    // The previous frame may still be using the buffers of the view.
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
    glCopyNamedBufferSubData(_commandTemplateBuffer.GetId(), commandBuffer.GetId(), 0, 0, static_cast<GLsizeiptr>(_commands.size() * sizeof(DrawCommand)));

    cullingShader.UseProgram();
    std::array<glm::vec4, 6> planes{};
    std::ranges::transform(frustum.Planes, planes.begin(), [](const Plane& plane) { return glm::vec4{plane.Normal, plane.Distance}; });
    cullingShader.SetUniformVec4Array("Planes", planes);
    cullingShader.SetUniformUint("InstanceCount", GetInstanceCount());
    cullingShader.SetUniformUint("LayerBit", layerBit);

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, InstanceBinding, _instanceBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VisibleInstanceBinding, visibleInstanceBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, DrawableInfoBinding, _drawableInfoBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, CommandBinding, commandBuffer.GetId());
    glDispatchCompute((GetInstanceCount() + CullingGroupSize - 1) / CullingGroupSize, 1, 1);

    glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
}

void GpuScene::BindForDrawing(const std::size_t view) const {
    assert(view < _views.size());
    glBindVertexArray(_meshes.GetVertexArray());
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _views[view].CommandBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, InstanceBinding, _instanceBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VisibleInstanceBinding, _views[view].VisibleInstanceBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, DrawableInfoBinding, _drawableInfoBuffer.GetId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MaterialBinding, _materialBuffer.GetId());
}

void GpuScene::DrawCommands(const uint32_t firstCommand, const uint32_t commandCount, const bool areTwoSided) {
    if (commandCount == 0) {
        return;
    }
    // The back faces are culled everywhere else: see Window.
    if (areTwoSided) {
        glDisable(GL_CULL_FACE);
    }
    glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, reinterpret_cast<const void*>(firstCommand * sizeof(DrawCommand)),
                                static_cast<GLsizei>(commandCount), 0);
    if (areTwoSided) {
        glEnable(GL_CULL_FACE);
    }
}

void GpuScene::DrawAllCommands() const {
    // The batches that follow each other and show the same sides are drawn together. A material may have changed sides since the
    // batches were put in order: then there are more draw calls, not wrong ones.
    uint32_t firstCommand{0};
    uint32_t commandCount{0};
    auto areTwoSided{false};
    for (const auto& batch : _batches) {
        const auto* const material{_materials.Get(batch.Material)};
        const auto isTwoSided{material && material->IsTwoSided};
        if (isTwoSided != areTwoSided) {
            DrawCommands(firstCommand, commandCount, areTwoSided);
            firstCommand = batch.FirstCommand;
            commandCount = 0;
            areTwoSided = isTwoSided;
        }
        commandCount += batch.CommandCount;
    }
    DrawCommands(firstCommand, commandCount, areTwoSided);
}

#pragma endregion

#pragma region Getters

const std::vector<DrawBatch>& GpuScene::GetBatches() const {
    return _batches;
}

uint32_t GpuScene::GetCommandCount() const {
    return static_cast<uint32_t>(_commands.size());
}

uint32_t GpuScene::GetInstanceCount() const {
    return static_cast<uint32_t>(_instances.size());
}

entt::entity GpuScene::GetInstanceEntity(const uint32_t index) const {
    return _instanceEntities[index];
}

uint32_t GpuScene::GetUploadedInstanceCount() const {
    return _uploadedInstanceCount;
}

#pragma endregion

std::vector<entt::entity> GpuScene::ReadVisibleEntities(const std::size_t view) const {
    if (view >= _views.size() || _commands.empty()) {
        return {};
    }
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    std::vector<DrawCommand> commands(_commands.size());
    std::vector<uint32_t> visibleInstances(_instances.size());
    glGetNamedBufferSubData(_views[view].CommandBuffer.GetId(), 0, static_cast<GLsizeiptr>(commands.size() * sizeof(DrawCommand)), commands.data());
    glGetNamedBufferSubData(_views[view].VisibleInstanceBuffer.GetId(), 0, static_cast<GLsizeiptr>(visibleInstances.size() * sizeof(uint32_t)), visibleInstances.data());

    std::vector<entt::entity> entities{};
    for (const auto& command : commands) {
        for (uint32_t i{0}; i < command.InstanceCount; ++i) {
            entities.push_back(_instanceEntities[visibleInstances[command.BaseInstance + i]]);
        }
    }
    return entities;
}

CullingCounts GpuScene::ReadCullingCounts(const std::size_t view) const {
    CullingCounts counts{};
    const auto layerBit{view < _views.size() ? _views[view].LayerBit : uint32_t{0}};
    for (const auto& instance : _instances) {
        const auto commandIndex{_drawableInfos[instance.DrawableID].CommandIndex};
        if (commandIndex != NoCommand && (instance.HiddenLayers & layerBit) == 0) {
            ++counts.Instances;
            counts.Triangles += _commands[commandIndex].IndexCount / 3;
        }
    }
    if (view >= _views.size() || _commands.empty()) {
        return counts;
    }
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    std::vector<DrawCommand> commands(_commands.size());
    glGetNamedBufferSubData(_views[view].CommandBuffer.GetId(), 0, static_cast<GLsizeiptr>(commands.size() * sizeof(DrawCommand)), commands.data());
    for (const auto& command : commands) {
        counts.KeptInstances += command.InstanceCount;
        counts.KeptTriangles += uint64_t{command.IndexCount / 3} * command.InstanceCount;
    }
    return counts;
}

#pragma region Registry signals

void GpuScene::_onComponentConstructed(entt::registry& registry, const entt::entity entity) {
    if (registry.all_of<Mesh, Material, WorldTransform>(entity) && _findSlot(entity) == NoSlot) {
        _add(entity);
    }
}

void GpuScene::_onComponentDestroyed(entt::registry&, const entt::entity entity) {
    if (_findSlot(entity) != NoSlot) {
        _remove(entity);
    }
}

void GpuScene::_onTransformUpdated(entt::registry&, const entt::entity entity) {
    if (const auto slot{_findSlot(entity)}; slot != NoSlot) {
        _markDirty(slot);
    }
}

void GpuScene::_onDrawableUpdated(entt::registry&, const entt::entity entity) {
    if (_findSlot(entity) != NoSlot) {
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

void GpuScene::_updateHiddenLayers(const entt::entity entity, const entt::entity leavingOut) {
    const auto update{[&](const entt::entity meshEntity) {
        if (const auto slot{_findSlot(meshEntity)}; slot != NoSlot) {
            _instances[slot].HiddenLayers = _findHiddenLayers(meshEntity, leavingOut);
            _markDirty(slot);
        }
    }};
    update(entity);
    if (const auto* const node{_registry.try_get<const MeshNode>(entity)}) {
        std::ranges::for_each(node->Meshes, update);
    }
}

#pragma endregion

#pragma region Instances and drawables

uint32_t GpuScene::_findSlot(const entt::entity entity) const {
    const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
    return index < _slots.size() ? _slots[index] : NoSlot;
}

uint32_t GpuScene::_findHiddenLayers(const entt::entity meshEntity, const entt::entity leavingOut) const {
    const auto bitsOf{[&](const entt::entity entity) {
        const auto* const hidden{entity != leavingOut && _registry.valid(entity) ? _registry.try_get<const HiddenInLayers>(entity) : nullptr};
        return hidden ? static_cast<uint32_t>(hidden->Layers.Bits.to_ulong()) : uint32_t{0};
    }};
    const auto* const owner{_registry.try_get<const MeshOwner>(meshEntity)};
    return bitsOf(meshEntity) | (owner ? bitsOf(owner->Node) : uint32_t{0});
}

void GpuScene::_add(const entt::entity entity) {
    const auto slot{static_cast<uint32_t>(_instances.size())};

    const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
    if (index >= _slots.size()) {
        _slots.resize(index + 1, NoSlot);
    }
    _slots[index] = slot;

    // The transform is read by Update(): it may still change until then.
    InstanceData instance{};
    instance.DrawableID = _addToDrawable({_registry.get<const Mesh>(entity).Value, _registry.get<const Material>(entity).Value});
    instance.HiddenLayers = _findHiddenLayers(entity);
    _instances.push_back(instance);
    _instanceEntities.push_back(entity);
    _isSlotDirty.push_back(false);
    _markDirty(slot);
}

void GpuScene::_remove(const entt::entity entity) {
    const auto slot{_findSlot(entity)};
    const auto lastSlot{static_cast<uint32_t>(_instances.size() - 1)};
    _slots[static_cast<std::size_t>(entt::to_entity(entity))] = NoSlot;
    _removeFromDrawable(_instances[slot].DrawableID);

    // The last instance takes the free slot, so that they stay contiguous.
    if (slot != lastSlot) {
        _instances[slot] = _instances[lastSlot];
        _instanceEntities[slot] = _instanceEntities[lastSlot];
        _slots[static_cast<std::size_t>(entt::to_entity(_instanceEntities[slot]))] = slot;
        _markDirty(slot);
    }
    _instances.pop_back();
    _instanceEntities.pop_back();
    _isSlotDirty.pop_back();
}

void GpuScene::_markDirty(const uint32_t slot) {
    if (!_isSlotDirty[slot]) {
        _isSlotDirty[slot] = true;
        _dirtySlots.push_back(slot);
    }
}

uint32_t GpuScene::_addToDrawable(const DrawableKey& key) {
    _areCommandsDirty = true;
    const auto [it, isNew]{_drawableIDs.try_emplace(key, static_cast<uint32_t>(_drawables.size()))};
    if (isNew) {
        if (_freeDrawableIDs.empty()) {
            _drawables.emplace_back();
        } else {
            it->second = _freeDrawableIDs.back();
            _freeDrawableIDs.pop_back();
        }
        _drawables[it->second].Key = key;
    }
    ++_drawables[it->second].InstanceCount;
    return it->second;
}

void GpuScene::_removeFromDrawable(const uint32_t drawableID) {
    _areCommandsDirty = true;
    auto& drawable{_drawables[drawableID]};
    if (--drawable.InstanceCount == 0) {
        _drawableIDs.erase(drawable.Key);
        _freeDrawableIDs.push_back(drawableID);
    }
}

#pragma endregion

#pragma region Uploads

void GpuScene::_updateInstances() {
    _uploadedInstanceCount = 0;
    // Instances may have been removed after being marked.
    std::erase_if(_dirtySlots, [this](const uint32_t slot) { return slot >= _instances.size() || !_isSlotDirty[slot]; });
    const auto& worldTransforms{_registry.storage<WorldTransform>()};
    for (const auto slot : _dirtySlots) {
        const auto& transform{worldTransforms.get(_instanceEntities[slot]).Value};
        auto& instance{_instances[slot]};
        instance.WorldPositionAndScale = glm::vec4{transform.Position, transform.Scale};
        instance.WorldRotation = glm::vec4{transform.Rotation.x, transform.Rotation.y, transform.Rotation.z, transform.Rotation.w};
        _isSlotDirty[slot] = false;
    }

    const auto upload{[this](const std::size_t first, const std::size_t count) {
        glNamedBufferSubData(_instanceBuffer.GetId(), static_cast<GLintptr>(first * sizeof(InstanceData)),
                             static_cast<GLsizeiptr>(count * sizeof(InstanceData)), &_instances[first]);
        _uploadedInstanceCount += static_cast<uint32_t>(count);
    }};

    if (_instances.size() > _instanceCapacity) {
        _instanceCapacity = EnsureCapacity(_instanceBuffer.GetId(), _instanceCapacity, _instances.size(), sizeof(InstanceData));
        upload(0, _instances.size());
    } else if (_dirtySlots.size() > _instances.size() / 4) {
        // So many changes that a single large upload is faster.
        upload(0, _instances.size());
    } else if (!_dirtySlots.empty()) {
        // One upload for each run of close slots: sending a few unchanged instances is cheaper than another upload.
        constexpr uint32_t maxGap{16};
        std::ranges::sort(_dirtySlots);
        auto first{_dirtySlots.front()};
        auto last{first};
        for (const auto slot : _dirtySlots) {
            if (slot > last + maxGap) {
                upload(first, last - first + 1);
                first = slot;
            }
            last = slot;
        }
        upload(first, last - first + 1);
    }
    _dirtySlots.clear();
}

void GpuScene::_updateCommands() {
    _areCommandsDirty = false;

    // The drawables with instances, grouped by material.
    std::map<Handle<MaterialAsset>, std::size_t> groupIndices{};
    std::vector<std::vector<uint32_t>> groups{};
    for (uint32_t drawableID{0}; drawableID < _drawables.size(); ++drawableID) {
        const auto& [key, instanceCount]{_drawables[drawableID]};
        if (instanceCount == 0 || !_meshes.Get(key.Mesh) || !_materials.Get(key.Material)) {
            continue;
        }
        const auto [it, isNew]{groupIndices.try_emplace(key.Material, groups.size())};
        if (isNew) {
            groups.emplace_back();
        }
        groups[it->second].push_back(drawableID);
    }
    // The two-sided materials last: what draws everything at once changes the face culling only once (see DrawAllCommands).
    std::ranges::stable_partition(groups, [this](const std::vector<uint32_t>& group) {
        return !_materials.Get(_drawables[group.front()].Key.Material)->IsTwoSided;
    });

    _commands.clear();
    _batches.clear();
    _drawableInfos.assign(_drawables.size(), DrawableInfo{});
    uint32_t baseInstance{0};
    for (const auto& group : groups) {
        _batches.push_back(DrawBatch{_drawables[group.front()].Key.Material, static_cast<uint32_t>(_commands.size()), static_cast<uint32_t>(group.size())});
        for (const auto drawableID : group) {
            const auto& [key, instanceCount]{_drawables[drawableID]};
            const auto& mesh{*_meshes.Get(key.Mesh)};
            auto& drawableInfo{_drawableInfos[drawableID]};
            drawableInfo.BoundsCenter = glm::vec4{mesh.Bounds.GetCenter(), 0.f};
            drawableInfo.BoundsExtent = glm::vec4{mesh.Bounds.GetExtent(), 0.f};
            drawableInfo.CommandIndex = static_cast<uint32_t>(_commands.size());
            drawableInfo.BaseInstance = baseInstance;
            drawableInfo.MaterialIndex = static_cast<uint32_t>(_batches.size() - 1);
            _commands.push_back(DrawCommand{mesh.IndexCount, 0, mesh.FirstIndex, static_cast<int32_t>(mesh.BaseVertex), baseInstance});
            baseInstance += instanceCount;
        }
    }

    if (!_commands.empty()) {
        SetBufferData(_drawableInfoBuffer.GetId(), _drawableInfos);
        SetBufferData(_commandTemplateBuffer.GetId(), _commands);
    }
}

void GpuScene::_updateBounds() {
    for (uint32_t drawableID{0}; drawableID < _drawableInfos.size(); ++drawableID) {
        auto& drawableInfo{_drawableInfos[drawableID]};
        const auto* const mesh{_meshes.Get(_drawables[drawableID].Key.Mesh)};
        if (drawableInfo.CommandIndex != NoCommand && mesh) {
            drawableInfo.BoundsCenter = glm::vec4{mesh->Bounds.GetCenter(), 0.f};
            drawableInfo.BoundsExtent = glm::vec4{mesh->Bounds.GetExtent(), 0.f};
        }
    }
    if (!_commands.empty()) {
        SetBufferData(_drawableInfoBuffer.GetId(), _drawableInfos);
    }
}

void GpuScene::_updateMaterials() {
    std::vector<MaterialData> materials{};
    materials.reserve(_batches.size());
    for (const auto& batch : _batches) {
        // Not null: a batch is made only for a material that is there. Its textures are there while it is (MaterialStore).
        const auto& material{*_materials.Get(batch.Material)};
        materials.push_back({.DiffuseColor = material.ColorDiffuse,
                             .SpecularColor = material.ColorSpecular,
                             .HasTextureDiffuse = material.TextureDiffuse ? 1u : 0u,
                             .HasTextureSpecular = material.TextureSpecular ? 1u : 0u});
    }
    if (!materials.empty()) {
        SetBufferData(_materialBuffer.GetId(), materials);
    }
}

#pragma endregion
