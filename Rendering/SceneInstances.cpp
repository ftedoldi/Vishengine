#include "SceneInstances.h"

#include "Components/Transforms/WorldTransform.h"

#include <algorithm>
#include <cassert>

namespace {

using VE::Scene::InstanceData;

// The unchanged instances that are sent between two that changed: a few of them are cheaper than another upload.
constexpr uint32_t MaxGap{16};

std::size_t IndexOf(const entt::entity entity) {
    return static_cast<std::size_t>(entt::to_entity(entity));
}

}

SceneInstances::SceneInstances(GpuDevice& device) : _buffer{device, GpuBufferUsage::Storage} {}

#pragma region Changes

void SceneInstances::Add(const entt::entity entity, const uint32_t drawableID, const uint32_t hiddenLayers) {
    assert(!Contains(entity));
    const auto slot{static_cast<uint32_t>(_instances.size())};
    if (IndexOf(entity) >= _slots.size()) {
        _slots.resize(IndexOf(entity) + 1, NoSlot);
    }
    _slots[IndexOf(entity)] = slot;
    // The transform is read by Upload(): it may still change until then.
    _instances.push_back({.DrawableID = drawableID, .HiddenLayers = hiddenLayers});
    _entities.push_back(entity);
    _isSlotDirty.push_back(false);
    _markSlotDirty(slot);
}

uint32_t SceneInstances::Remove(const entt::entity entity) {
    assert(Contains(entity));
    const uint32_t slot{_findSlot(entity)};
    const uint32_t drawableID{_instances[slot].DrawableID};
    const auto lastSlot{static_cast<uint32_t>(_instances.size() - 1)};
    _slots[IndexOf(entity)] = NoSlot;
    // The last instance takes the free slot, so that they stay contiguous.
    if (slot != lastSlot) {
        _instances[slot] = _instances[lastSlot];
        _entities[slot] = _entities[lastSlot];
        _slots[IndexOf(_entities[slot])] = slot;
        _markSlotDirty(slot);
    }
    _instances.pop_back();
    _entities.pop_back();
    _isSlotDirty.pop_back();
    return drawableID;
}

void SceneInstances::MarkDirty(const entt::entity entity) {
    assert(Contains(entity));
    _markSlotDirty(_findSlot(entity));
}

void SceneInstances::SetHiddenLayers(const entt::entity entity, const uint32_t hiddenLayers) {
    assert(Contains(entity));
    const uint32_t slot{_findSlot(entity)};
    _instances[slot].HiddenLayers = hiddenLayers;
    _markSlotDirty(slot);
}

void SceneInstances::Upload(const entt::registry& registry, const uint32_t extraCount) {
    _uploadedCount = 0;
    // Instances may have been removed after being marked.
    std::erase_if(_dirtySlots, [this](const uint32_t slot) { return slot >= _instances.size() || !_isSlotDirty[slot]; });
    const auto worldTransforms{registry.view<const WorldTransform>()};
    for (const uint32_t slot : _dirtySlots) {
        const auto& transform{worldTransforms.get<const WorldTransform>(_entities[slot]).Value};
        _instances[slot].WorldPosition = transform.Position;
        _instances[slot].WorldScale = transform.Scale;
        _instances[slot].WorldRotation = glm::vec4{transform.Rotation.x, transform.Rotation.y, transform.Rotation.z, transform.Rotation.w};
        _isSlotDirty[slot] = false;
    }

    const std::size_t neededBytes{(_instances.size() + extraCount) * sizeof(InstanceData)};
    const bool hasRoom{neededBytes <= _buffer.GetBytes()};
    _buffer.Reserve(neededBytes);
    if (_instances.empty()) {
        // Only the others are there.
    } else if (!hasRoom || _dirtySlots.size() > _instances.size() / 4) {
        // The buffer is another one, or so many changed that a single large upload is faster.
        _uploadSlots(0, _instances.size());
    } else if (!_dirtySlots.empty()) {
        std::ranges::sort(_dirtySlots);
        uint32_t first{_dirtySlots.front()};
        uint32_t last{first};
        for (const uint32_t slot : _dirtySlots) {
            if (slot > last + MaxGap) {
                _uploadSlots(first, last - first + 1);
                first = slot;
            }
            last = slot;
        }
        _uploadSlots(first, last - first + 1);
    }
    _dirtySlots.clear();
}

#pragma endregion

#pragma region Getters

bool SceneInstances::Contains(const entt::entity entity) const {
    return _findSlot(entity) != NoSlot;
}

uint32_t SceneInstances::GetCount() const {
    return static_cast<uint32_t>(_instances.size());
}

entt::entity SceneInstances::GetEntity(const uint32_t index) const {
    return _entities[index];
}

std::span<const VE::Scene::InstanceData> SceneInstances::GetAll() const {
    return _instances;
}

const GpuBuffer& SceneInstances::GetBuffer() const {
    return _buffer;
}

uint32_t SceneInstances::GetUploadedCount() const {
    return _uploadedCount;
}

#pragma endregion

uint32_t SceneInstances::_findSlot(const entt::entity entity) const {
    return IndexOf(entity) < _slots.size() ? _slots[IndexOf(entity)] : NoSlot;
}

void SceneInstances::_markSlotDirty(const uint32_t slot) {
    if (!_isSlotDirty[slot]) {
        _isSlotDirty[slot] = true;
        _dirtySlots.push_back(slot);
    }
}

void SceneInstances::_uploadSlots(const std::size_t first, const std::size_t count) {
    _buffer.Update(first, std::span{_instances}.subspan(first, count));
    _uploadedCount += static_cast<uint32_t>(count);
}
