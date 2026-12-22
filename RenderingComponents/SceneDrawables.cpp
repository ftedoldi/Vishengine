#include "SceneDrawables.h"

#include <cassert>

uint32_t SceneDrawables::AddInstance(const DrawableKey& key) {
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
    ++_drawables[it->second].InstanceCount;
    return it->second;
}

void SceneDrawables::RemoveInstance(const uint32_t drawableID) {
    Drawable& drawable{_drawables[drawableID]};
    assert(drawable.InstanceCount > 0);
    if (--drawable.InstanceCount == 0) {
        _ids.erase(drawable.Key);
        _freeIDs.push_back(drawableID);
    }
}

std::span<const Drawable> SceneDrawables::GetAll() const {
    return _drawables;
}
