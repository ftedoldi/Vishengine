#include "SceneDrawList.h"

#include "AssetStores/MeshAsset.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <tuple>
#include <utility>

namespace {

using VE::Scene::DrawableInfo;
using VE::Scene::DrawCommand;
using VE::Scene::MaterialData;

void SetBounds(DrawableInfo& info, const MeshAsset& mesh) {
    info.BoundsCenter = glm::vec4{mesh.Bounds.GetCenter(), 0.f};
    info.BoundsExtent = glm::vec4{mesh.Bounds.GetHalfExtents(), 0.f};
}

// The IDs of the drawables that can be drawn, grouped by material: in the order of the kinds of surfaces, and in each the two-sided ones after
// the others, so that what draws without textures changes the face culling only once.
std::vector<std::vector<uint32_t>> GroupByMaterial(const std::span<const Drawable> drawables, const MeshStore& meshes, const MaterialStore& materials) {
    std::map<Handle<MaterialAsset>, std::size_t> groupIndices{};
    std::vector<std::vector<uint32_t>> groups{};
    for (uint32_t drawableID{0}; drawableID < drawables.size(); ++drawableID) {
        const auto& [key, instanceCount]{drawables[drawableID]};
        if (instanceCount == 0 || !meshes.Get(key.Mesh) || !materials.Get(key.Material)) {
            continue;
        }
        const auto [it, isNew]{groupIndices.try_emplace(key.Material, groups.size())};
        if (isNew) {
            groups.emplace_back();
        }
        groups[it->second].push_back(drawableID);
    }
    std::ranges::stable_sort(groups, {}, [&](const std::vector<uint32_t>& group) {
        const MaterialAsset& material{*materials.Get(drawables[group.front()].Key.Material)};
        return std::tuple{material.GetAlphaMode(), material.IsTwoSided};
    });
    return groups;
}

}

SceneDrawList::SceneDrawList(GpuDevice& device)
    : _commandTemplateBuffer{device, GpuBufferUsage::Storage},
      _drawableInfoBuffer{device, GpuBufferUsage::Storage},
      _materialBuffer{device, GpuBufferUsage::Storage} {}

#pragma region Changes

void SceneDrawList::MarkStale() {
    _isStale = true;
}

void SceneDrawList::Update(const std::span<const Drawable> drawables, const MeshStore& meshes, const MaterialStore& materials) {
    const auto meshBoundsVersion{std::exchange(_meshBoundsVersion, meshes.GetBoundsVersion())};
    const auto materialVersion{std::exchange(_materialVersion, materials.GetVersion())};
    if (std::exchange(_isStale, false)) {
        _rebuild(drawables, meshes, materials);
        return;
    }
    // A cloth changes shape at every frame.
    if (meshBoundsVersion != _meshBoundsVersion) {
        _updateBounds(drawables, meshes);
    }
    if (materialVersion != _materialVersion) {
        _updateMaterials(materials);
    }
}

#pragma endregion

#pragma region Getters

const std::vector<DrawBatch>& SceneDrawList::GetBatches() const {
    return _batches;
}

uint32_t SceneDrawList::GetCommandCount() const {
    return static_cast<uint32_t>(_commands.size());
}

const DrawCommand* SceneDrawList::FindCommand(const uint32_t drawableID) const {
    const uint32_t commandIndex{drawableID < _drawableInfos.size() ? _drawableInfos[drawableID].CommandIndex : VE::Scene::NoCommand};
    return commandIndex == VE::Scene::NoCommand ? nullptr : &_commands[commandIndex];
}

const GpuBuffer& SceneDrawList::GetCommandTemplateBuffer() const {
    return _commandTemplateBuffer;
}

const GpuBuffer& SceneDrawList::GetDrawableInfoBuffer() const {
    return _drawableInfoBuffer;
}

const GpuBuffer& SceneDrawList::GetMaterialBuffer() const {
    return _materialBuffer;
}

#pragma endregion

void SceneDrawList::_rebuild(const std::span<const Drawable> drawables, const MeshStore& meshes, const MaterialStore& materials) {
    _commands.clear();
    _batches.clear();
    _drawableInfos.assign(drawables.size(), {});
    uint32_t baseInstance{0};
    for (const auto& group : GroupByMaterial(drawables, meshes, materials)) {
        const auto batch{static_cast<uint32_t>(_batches.size())};
        _batches.push_back({.Material = drawables[group.front()].Key.Material, .FirstCommand = GetCommandCount(), .CommandCount = static_cast<uint32_t>(group.size())});
        for (const uint32_t drawableID : group) {
            const auto& [key, instanceCount]{drawables[drawableID]};
            const MeshAsset& mesh{*meshes.Get(key.Mesh)};
            _drawableInfos[drawableID] = {.CommandIndex = GetCommandCount(), .BaseInstance = baseInstance, .MaterialIndex = batch};
            SetBounds(_drawableInfos[drawableID], mesh);
            _commands.push_back({.IndexCount = mesh.IndexCount,
                                 .FirstIndex = mesh.FirstIndex,
                                 .BaseVertex = static_cast<int32_t>(mesh.BaseVertex),
                                 .BaseInstance = baseInstance});
            baseInstance += instanceCount;
        }
    }
    if (!_commands.empty()) {
        _drawableInfoBuffer.SetData(_drawableInfos);
        _commandTemplateBuffer.SetData(_commands);
    }
    _updateMaterials(materials);
}

void SceneDrawList::_updateBounds(const std::span<const Drawable> drawables, const MeshStore& meshes) {
    for (auto drawableID{0uz}; drawableID < _drawableInfos.size(); ++drawableID) {
        const MeshAsset* const mesh{meshes.Get(drawables[drawableID].Key.Mesh)};
        if (_drawableInfos[drawableID].CommandIndex != VE::Scene::NoCommand && mesh) {
            SetBounds(_drawableInfos[drawableID], *mesh);
        }
    }
    if (!_commands.empty()) {
        _drawableInfoBuffer.SetData(_drawableInfos);
    }
}

void SceneDrawList::_updateMaterials(const MaterialStore& materials) {
    std::vector<MaterialData> data{};
    data.reserve(_batches.size());
    std::ranges::transform(_batches, std::back_inserter(data), [&materials](const DrawBatch& batch) {
        // Not null: a batch is made only for a material that is there. Its textures are there while it is (MaterialStore).
        const MaterialAsset& material{*materials.Get(batch.Material)};
        return MaterialData{.DiffuseColor = material.ColorDiffuse,
                            .SpecularColor = material.ColorSpecular,
                            .HasTextureDiffuse = material.TextureDiffuse ? 1u : 0u,
                            .HasTextureSpecular = material.TextureSpecular ? 1u : 0u,
                            .Opacity = material.Opacity,
                            .IsMasked = material.IsMasked ? 1u : 0u};
    });
    if (!data.empty()) {
        _materialBuffer.SetData(data);
    }
}
