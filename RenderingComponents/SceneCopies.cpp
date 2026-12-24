#include "SceneCopies.h"

#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/HiddenLayers.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <functional>
#include <numeric>
#include <utility>

namespace {

// The block PushConstants of CopyInstances.glsl (std140): a number takes the four bytes after a vec3.
struct CopyConstants {
    glm::vec3 Origin{};
    float Alpha{};
    float Scale{};
    uint32_t FirstPlace{};
    uint32_t FirstInstance{};
    uint32_t Count{};
    uint32_t DrawableID{};
    uint32_t HiddenLayers{};
};

static_assert(sizeof(CopyConstants) == 40 && offsetof(CopyConstants, Scale) == 16 && offsetof(CopyConstants, HiddenLayers) == 36);

bool AreAlike(const DrawnCopies& first, const DrawnCopies& second) {
    return first.Key == second.Key && first.Count == second.Count;
}

}

SceneCopies::SceneCopies(GpuDevice& device) : _device{device} {}

bool SceneCopies::Take(const MeshCopies& copies, const entt::registry& registry, SceneDrawables& drawables) {
    _taken.clear();
    for (const auto* const groups : {&copies.Groups, &copies.GroupsOnGpu}) {
        for (const auto& group : *groups) {
            _taken.push_back({.Key = {.Mesh = group.Shape, .Material = group.Look},
                              .Count = group.Count,
                              .Owner = group.Owner,
                              .HiddenLayers = VE::Scene::FindHiddenLayers(registry, group.Owner)});
        }
    }
    const auto areOthers{!std::ranges::equal(_taken, _drawn, AreAlike)};
    if (areOthers) {
        // The new ones first: a drawable that stays keeps its ID.
        for (auto& taken : _taken) {
            taken.DrawableID = drawables.AddInstances(taken.Key, taken.Count);
        }
        for (const auto& drawn : _drawn) {
            drawables.RemoveInstances(drawn.DrawableID, drawn.Count);
        }
    } else {
        for (auto i{0uz}; i < _taken.size(); ++i) {
            _taken[i].DrawableID = _drawn[i].DrawableID;
        }
    }
    std::swap(_taken, _drawn);
    _count = std::ranges::fold_left(_drawn, 0u, [](const uint32_t count, const DrawnCopies& drawn) { return count + drawn.Count; });
    return areOthers;
}

void SceneCopies::Write(const MeshCopies& copies, const GpuBuffer& instances, const uint32_t firstInstance, const GpuPipeline& shader) {
    assert(copies.Groups.size() + copies.GroupsOnGpu.size() == _drawn.size());
    _writeInstances(copies, instances, firstInstance);
    if (!copies.GroupsOnGpu.empty()) {
        _dispatch(copies, instances, firstInstance + static_cast<uint32_t>(_instances.size()), shader);
    }
}

std::span<const DrawnCopies> SceneCopies::GetAll() const {
    return _drawn;
}

uint32_t SceneCopies::GetCount() const {
    return _count;
}

entt::entity SceneCopies::FindOwner(const uint32_t index) const {
    assert(index < _count);
    uint32_t first{0};
    const auto found{std::ranges::find_if(_drawn, [&](const DrawnCopies& drawn) {
        first += drawn.Count;
        return index < first;
    })};
    return found->Owner;
}

void SceneCopies::_writeInstances(const MeshCopies& copies, const GpuBuffer& instances, const uint32_t firstInstance) {
    _instances.clear();
    for (auto i{0uz}; i < copies.Groups.size(); ++i) {
        const auto& group{copies.Groups[i]};
        for (const auto place : copies.Places.subspan(group.First, group.Count)) {
            _instances.push_back({.WorldPosition = place,
                                  .DrawableID = _drawn[i].DrawableID,
                                  .WorldRotation = {0.f, 0.f, 0.f, 1.f},
                                  .WorldScale = glm::vec3{group.Scale},
                                  .HiddenLayers = _drawn[i].HiddenLayers});
        }
    }
    if (!_instances.empty()) {
        instances.Update(firstInstance, _instances);
    }
}

void SceneCopies::_dispatch(const MeshCopies& copies, const GpuBuffer& instances, uint32_t firstInstance, const GpuPipeline& shader) const {
    const auto& [positions, previousPositions, alpha, origin]{copies.PlacesOnGpu};
    assert(positions && previousPositions);
    auto& commands{_device.GetCommands()};
    commands.Use(shader);
    commands.BindStorageBuffer(VE::Bindings::SceneInstanceBinding, instances);
    commands.BindStorageBuffer(VE::Bindings::CopyPlaceBinding, *positions);
    commands.BindStorageBuffer(VE::Bindings::CopyPreviousPlaceBinding, *previousPositions);
    for (auto i{0uz}; i < copies.GroupsOnGpu.size(); ++i) {
        const auto& group{copies.GroupsOnGpu[i]};
        const auto& drawn{_drawn[copies.Groups.size() + i]};
        commands.SetPushConstants(CopyConstants{.Origin = origin,
                                                .Alpha = alpha,
                                                .Scale = group.Scale,
                                                .FirstPlace = group.First,
                                                .FirstInstance = firstInstance,
                                                .Count = group.Count,
                                                .DrawableID = drawn.DrawableID,
                                                .HiddenLayers = drawn.HiddenLayers});
        commands.DispatchFor(group.Count);
        firstInstance += group.Count;
    }
}
