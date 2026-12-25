#include "SceneViews.h"

#include <cassert>
#include <utility>

SceneViews::SceneViews(GpuDevice& device) : _device{device} {}

#pragma region Frame

void SceneViews::FreeAll() {
    _acquiredCount = 0;
}

std::size_t SceneViews::Prepare(const Handle<Framebuffer> output) {
    const auto [shown, isNew]{_shown.try_emplace(output, _views.size())};
    if (isNew) {
        _makeUpTo(shown->second);
    }
    return shown->second;
}

std::size_t SceneViews::Acquire() {
    if (_acquiredCount == _temporary.size()) {
        _temporary.push_back(_views.size());
        _makeUpTo(_temporary.back());
    }
    return _temporary[_acquiredCount++];
}

CulledView& SceneViews::BeginCulling(const std::size_t view, const RenderLayer layer) {
    _drawn.reset();
    _makeUpTo(view);
    _views[view].LayerBit = uint32_t{1} << std::to_underlying(layer);
    return _views[view];
}

const CulledInstances& SceneViews::BeginDrawing(const std::size_t view, const CulledPart part) {
    _drawn = {view, part};
    return _find(view, part);
}

#pragma endregion

#pragma region Getters

const CulledInstances& SceneViews::GetDrawn() const {
    assert(_drawn && "BindForDrawing() comes after the last Cull()");
    return _find(_drawn->first, _drawn->second);
}

const CulledView* SceneViews::Find(const std::size_t view) const {
    return view < _views.size() ? &_views[view] : nullptr;
}

#pragma endregion

void SceneViews::_makeUpTo(const std::size_t view) {
    const auto makeInstances{[this] {
        return CulledInstances{.Commands = GpuBuffer{_device, GpuBufferUsage::Storage | GpuBufferUsage::Indirect}, .Instances = GpuBuffer{_device, GpuBufferUsage::Storage}};
    }};
    while (_views.size() <= view) {
        _views.push_back({.Visible = makeInstances(), .Late = makeInstances(), .Visibility = GpuBuffer{_device, GpuBufferUsage::Storage}});
    }
}

const CulledInstances& SceneViews::_find(const std::size_t view, const CulledPart part) const {
    assert(view < _views.size());
    return part == CulledPart::Late ? _views[view].Late : _views[view].Visible;
}
