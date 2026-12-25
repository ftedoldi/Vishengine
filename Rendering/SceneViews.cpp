#include "SceneViews.h"

#include <cassert>
#include <utility>

SceneViews::SceneViews(GpuDevice& device) : _device{device} {}

#pragma region Frame

void SceneViews::FreeAll() {
    _acquiredCount = 0;
}

std::size_t SceneViews::Acquire() {
    return _acquiredCount++;
}

CulledView& SceneViews::BeginCulling(const std::size_t view, const RenderLayer layer) {
    _drawn.reset();
    while (_views.size() <= view) {
        _views.push_back({.Commands = GpuBuffer{_device, GpuBufferUsage::Storage | GpuBufferUsage::Indirect},
                          .VisibleInstances = GpuBuffer{_device, GpuBufferUsage::Storage}});
    }
    _views[view].LayerBit = uint32_t{1} << std::to_underlying(layer);
    return _views[view];
}

const CulledView& SceneViews::BeginDrawing(const std::size_t view) {
    assert(view < _views.size());
    _drawn = view;
    return _views[view];
}

#pragma endregion

#pragma region Getters

const CulledView& SceneViews::GetDrawn() const {
    assert(_drawn && "BindForDrawing() comes after the last Cull()");
    return _views[*_drawn];
}

const CulledView* SceneViews::Find(const std::size_t view) const {
    return view < _views.size() ? &_views[view] : nullptr;
}

#pragma endregion
