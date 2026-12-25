#include "SceneDrawables.h"

#include <cassert>

uint32_t SceneDrawables::AddInstances(const DrawableKey& key, const uint32_t count) {
    assert(count > 0);
    const auto [it, isNew]{_ids.try_emplace(key, static_cast<uint32_t>(_drawables.size()))};
    if (isNew) {
        if (_freeIDs.empty()) {
            _drawables.emplace_back();
        } else {
            it->second = _freeIDs.back();
            _freeIDs.pop_back();
        }
        _drawables[it->second].Key = key;
    }
    _drawables[it->second].InstanceCount += count;
    return it->second;
}

void SceneDrawables::RemoveInstances(const uint32_t drawableID, const uint32_t count) {
    Drawable& drawable{_drawables[drawableID]};
    assert(drawable.InstanceCount >= count);
    drawable.InstanceCount -= count;
    if (drawable.InstanceCount == 0) {
        _ids.erase(drawable.Key);
        _freeIDs.push_back(drawableID);
    }
}

std::span<const Drawable> SceneDrawables::GetAll() const {
    return _drawables;
}
