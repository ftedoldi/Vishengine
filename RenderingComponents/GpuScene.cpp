#include "GpuScene.h"

#include "Components/Mesh.h"
#include "Components/Transforms/WorldTransform.h"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <compare>
#include <map>

namespace {

// Bindings of the shader storage buffers, see the shaders.
constexpr GLuint InstanceBinding{0};
constexpr GLuint VisibleInstanceBinding{1};
constexpr GLuint MeshInfoBinding{2};
constexpr GLuint CommandBinding{3};

constexpr uint32_t CullingGroupSize{64};

// What makes two meshes drawable by the same draw call.
struct MaterialKey {
    std::vector<const Texture*> TexturesDiffuse{};
    std::vector<const Texture*> TexturesSpecular{};
    std::array<float, 7> Colors{};

    auto operator<=>(const MaterialKey&) const = default;
};

MaterialKey MakeMaterialKey(const MaterialData& material) {
    MaterialKey key{};
    for (const auto& texture : material.TexturesDiffuse) {
        key.TexturesDiffuse.push_back(texture.get());
    }
    for (const auto& texture : material.TexturesSpecular) {
        key.TexturesSpecular.push_back(texture.get());
    }
    key.Colors = {material.ColorDiffuse.r, material.ColorDiffuse.g, material.ColorDiffuse.b, material.ColorDiffuse.a,
                  material.ColorSpecular.r, material.ColorSpecular.g, material.ColorSpecular.b};
    return key;
}

template<typename T>
void SetBufferData(const GLuint buffer, const std::vector<T>& data) {
    glNamedBufferData(buffer, static_cast<GLsizeiptr>(data.size() * sizeof(T)), data.data(), GL_DYNAMIC_DRAW);
}

// Capacities grow geometrically, so that adding objects one by one does not reallocate every time.
void EnsureCapacity(const GLuint buffer, std::size_t& capacity, const std::size_t count, const std::size_t elementSize) {
    if (count > capacity) {
        capacity = std::max(count, capacity * 2);
        glNamedBufferData(buffer, static_cast<GLsizeiptr>(capacity * elementSize), nullptr, GL_DYNAMIC_DRAW);
    }
}

}

GpuScene::GpuScene(entt::registry& registry, const MeshController& meshController, const MaterialController& materialController)
    : _registry{registry}, _meshController{meshController}, _materialController{materialController} {
    glCreateBuffers(1, &_instanceBuffer);
    glCreateBuffers(1, &_meshInfoBuffer);
    glCreateBuffers(1, &_commandTemplateBuffer);

    _registry.on_construct<Mesh>().connect<&GpuScene::_onComponentConstructed>(this);
    _registry.on_construct<WorldTransform>().connect<&GpuScene::_onComponentConstructed>(this);
    _registry.on_update<Mesh>().connect<&GpuScene::_onMeshUpdated>(this);
    _registry.on_update<WorldTransform>().connect<&GpuScene::_onTransformUpdated>(this);
    _registry.on_destroy<Mesh>().connect<&GpuScene::_onComponentDestroyed>(this);
    _registry.on_destroy<WorldTransform>().connect<&GpuScene::_onComponentDestroyed>(this);

    for (const auto entity : _registry.view<Mesh, WorldTransform>()) {
        _add(entity);
    }
}

GpuScene::~GpuScene() {
    _registry.on_construct<Mesh>().disconnect(this);
    _registry.on_construct<WorldTransform>().disconnect(this);
    _registry.on_update<Mesh>().disconnect(this);
    _registry.on_update<WorldTransform>().disconnect(this);
    _registry.on_destroy<Mesh>().disconnect(this);
    _registry.on_destroy<WorldTransform>().disconnect(this);

    glDeleteBuffers(1, &_instanceBuffer);
    glDeleteBuffers(1, &_meshInfoBuffer);
    glDeleteBuffers(1, &_commandTemplateBuffer);
    for (const auto& view : _views) {
        glDeleteBuffers(1, &view.CommandBuffer);
        glDeleteBuffers(1, &view.VisibleInstanceBuffer);
    }
}

void GpuScene::_onComponentConstructed(entt::registry& registry, const entt::entity entity) {
    if (registry.all_of<Mesh, WorldTransform>(entity) && _findSlot(entity) == NoSlot) {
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

void GpuScene::_onMeshUpdated(entt::registry&, const entt::entity entity) {
    if (_findSlot(entity) != NoSlot) {
        _remove(entity);
        _add(entity);
    }
}

uint32_t GpuScene::_findSlot(const entt::entity entity) const {
    const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
    return index < _slots.size() ? _slots[index] : NoSlot;
}

void GpuScene::_add(const entt::entity entity) {
    const auto meshID{_registry.get<Mesh>(entity).MeshID};
    const auto slot{static_cast<uint32_t>(_instances.size())};

    const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
    if (index >= _slots.size()) {
        _slots.resize(index + 1, NoSlot);
    }
    _slots[index] = slot;

    // The transform is read by Update(): it may still change until then.
    InstanceData instance{};
    instance.MeshID = meshID;
    _instances.push_back(instance);
    _instanceEntities.push_back(entity);
    _isSlotDirty.push_back(false);
    _markDirty(slot);

    if (meshID >= _meshInstanceCounts.size()) {
        _meshInstanceCounts.resize(static_cast<std::size_t>(meshID) + 1);
    }
    ++_meshInstanceCounts[meshID];
    _areCommandsDirty = true;
}

void GpuScene::_remove(const entt::entity entity) {
    const auto slot{_findSlot(entity)};
    const auto lastSlot{static_cast<uint32_t>(_instances.size() - 1)};
    _slots[static_cast<std::size_t>(entt::to_entity(entity))] = NoSlot;
    --_meshInstanceCounts[_instances[slot].MeshID];
    _areCommandsDirty = true;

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

void GpuScene::Update() {
    _acquiredViewCount = 0;
    _updateInstances();
    if (_areCommandsDirty || _materialsRevision != _materialController.GetRevision()) {
        _updateCommands();
    }
}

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
        glNamedBufferSubData(_instanceBuffer, static_cast<GLintptr>(first * sizeof(InstanceData)),
                             static_cast<GLsizeiptr>(count * sizeof(InstanceData)), &_instances[first]);
        _uploadedInstanceCount += static_cast<uint32_t>(count);
    }};

    if (_instances.size() > _instanceCapacity) {
        EnsureCapacity(_instanceBuffer, _instanceCapacity, _instances.size(), sizeof(InstanceData));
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
    _materialsRevision = _materialController.GetRevision();

    // The meshes in use, grouped by material. The order is stable, so it does not depend on what was added or removed.
    struct MeshGroup {
        std::vector<uint32_t> MeshIDs{};
    };
    std::map<MaterialKey, std::size_t> groupIndices{};
    std::vector<MeshGroup> groups{};
    for (uint32_t meshID{0}; meshID < _meshInstanceCounts.size(); ++meshID) {
        if (_meshInstanceCounts[meshID] == 0 || !_meshController.HasMesh(meshID)) {
            continue;
        }
        const auto [it, isNew]{groupIndices.try_emplace(MakeMaterialKey(_materialController.GetMaterialData(meshID)), groups.size())};
        if (isNew) {
            groups.emplace_back();
        }
        groups[it->second].MeshIDs.push_back(meshID);
    }

    _commands.clear();
    _batches.clear();
    std::vector<MeshInfo> meshInfos(_meshInstanceCounts.size());
    uint32_t baseInstance{0};
    for (const auto& group : groups) {
        _batches.push_back(Batch{group.MeshIDs.front(), static_cast<uint32_t>(_commands.size()), static_cast<uint32_t>(group.MeshIDs.size())});
        for (const auto meshID : group.MeshIDs) {
            const auto& gpuData{_meshController.GetMeshGpuData(meshID)};
            auto& meshInfo{meshInfos[meshID]};
            meshInfo.BoundsCenter = glm::vec4{gpuData.Bounds.GetCenter(), 0.f};
            meshInfo.BoundsExtent = glm::vec4{gpuData.Bounds.GetExtent(), 0.f};
            meshInfo.CommandIndex = static_cast<uint32_t>(_commands.size());
            meshInfo.BaseInstance = baseInstance;
            _commands.push_back(DrawCommand{gpuData.IndexCount, 0, gpuData.FirstIndex, static_cast<int32_t>(gpuData.BaseVertex), baseInstance});
            baseInstance += _meshInstanceCounts[meshID];
        }
    }

    if (!_commands.empty()) {
        SetBufferData(_meshInfoBuffer, meshInfos);
        SetBufferData(_commandTemplateBuffer, _commands);
    }
}

void GpuScene::Cull(const std::size_t view, const Frustum& frustum, const Shader& cullingShader) {
    while (_views.size() <= view) {
        auto& newView{_views.emplace_back()};
        glCreateBuffers(1, &newView.CommandBuffer);
        glCreateBuffers(1, &newView.VisibleInstanceBuffer);
    }
    if (_commands.empty()) {
        return;
    }

    auto& [commandBuffer, commandCapacity, visibleInstanceBuffer, visibleInstanceCapacity]{_views[view]};
    EnsureCapacity(commandBuffer, commandCapacity, _commands.size(), sizeof(DrawCommand));
    EnsureCapacity(visibleInstanceBuffer, visibleInstanceCapacity, _instances.size(), sizeof(uint32_t));

    // The previous frame may still be using the buffers of the view.
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
    glCopyNamedBufferSubData(_commandTemplateBuffer, commandBuffer, 0, 0, static_cast<GLsizeiptr>(_commands.size() * sizeof(DrawCommand)));

    cullingShader.UseProgram();
    std::array<glm::vec4, 6> planes{};
    std::ranges::transform(frustum.Planes, planes.begin(), [](const Plane& plane) { return glm::vec4{plane.Normal, plane.Distance}; });
    cullingShader.SetUniformVec4Array("Planes", planes);
    cullingShader.SetUniformUint("InstanceCount", GetInstanceCount());

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, InstanceBinding, _instanceBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VisibleInstanceBinding, visibleInstanceBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MeshInfoBinding, _meshInfoBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, CommandBinding, commandBuffer);
    glDispatchCompute((GetInstanceCount() + CullingGroupSize - 1) / CullingGroupSize, 1, 1);

    glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
}

void GpuScene::BindForDrawing(const std::size_t view) const {
    assert(view < _views.size());
    glBindVertexArray(_meshController.GetVertexArray());
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _views[view].CommandBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, InstanceBinding, _instanceBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VisibleInstanceBinding, _views[view].VisibleInstanceBuffer);
}

void GpuScene::DrawCommands(const uint32_t firstCommand, const uint32_t commandCount) {
    if (commandCount > 0) {
        glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, reinterpret_cast<const void*>(firstCommand * sizeof(DrawCommand)),
                                    static_cast<GLsizei>(commandCount), 0);
    }
}

std::vector<entt::entity> GpuScene::ReadVisibleEntities(const std::size_t view) const {
    if (view >= _views.size() || _commands.empty()) {
        return {};
    }
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    std::vector<DrawCommand> commands(_commands.size());
    std::vector<uint32_t> visibleInstances(_instances.size());
    glGetNamedBufferSubData(_views[view].CommandBuffer, 0, static_cast<GLsizeiptr>(commands.size() * sizeof(DrawCommand)), commands.data());
    glGetNamedBufferSubData(_views[view].VisibleInstanceBuffer, 0, static_cast<GLsizeiptr>(visibleInstances.size() * sizeof(uint32_t)), visibleInstances.data());

    std::vector<entt::entity> entities{};
    for (const auto& command : commands) {
        for (uint32_t i{0}; i < command.InstanceCount; ++i) {
            entities.push_back(_instanceEntities[visibleInstances[command.BaseInstance + i]]);
        }
    }
    return entities;
}
