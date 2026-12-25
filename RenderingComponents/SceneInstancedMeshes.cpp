#include "SceneInstancedMeshes.h"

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

// The block PushConstants of WriteInstances.glsl (std140): a number takes the four bytes after a vec3.
struct InstancingConstants {
    glm::vec3 Origin{};
    float Alpha{};
    float Scale{};
    uint32_t FirstPosition{};
    uint32_t FirstInstance{};
    uint32_t Count{};
    uint32_t DrawableID{};
    uint32_t HiddenLayers{};
};

static_assert(sizeof(InstancingConstants) == 40 && offsetof(InstancingConstants, Scale) == 16 && offsetof(InstancingConstants, HiddenLayers) == 36);

bool AreAlike(const DrawnInstances& first, const DrawnInstances& second) {
    return first.Key == second.Key && first.Count == second.Count;
}

}

SceneInstancedMeshes::SceneInstancedMeshes(GpuDevice& device) : _device{device} {}

bool SceneInstancedMeshes::Take(const InstancedMeshes& instanced, const entt::registry& registry, SceneDrawables& drawables) {
    _taken.clear();
    for (const auto* const meshes : {&instanced.Meshes, &instanced.MeshesOnGpu}) {
        for (const auto& mesh : *meshes) {
            _taken.push_back({.Key = {.Mesh = mesh.Mesh, .Material = mesh.Material},
                              .Count = mesh.Count,
                              .Owner = mesh.Owner,
                              .HiddenLayers = VE::Scene::FindHiddenLayers(registry, mesh.Owner)});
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
    _count = std::ranges::fold_left(_drawn, 0u, [](const uint32_t count, const DrawnInstances& drawn) { return count + drawn.Count; });
    return areOthers;
}

void SceneInstancedMeshes::Write(const InstancedMeshes& instanced, const GpuBuffer& instances, const uint32_t firstInstance, const GpuPipeline& shader) {
    assert(instanced.Meshes.size() + instanced.MeshesOnGpu.size() == _drawn.size());
    _writeInstances(instanced, instances, firstInstance);
    if (!instanced.MeshesOnGpu.empty()) {
        _dispatch(instanced, instances, firstInstance + static_cast<uint32_t>(_instances.size()), shader);
    }
}

std::span<const DrawnInstances> SceneInstancedMeshes::GetAll() const {
    return _drawn;
}

uint32_t SceneInstancedMeshes::GetCount() const {
    return _count;
}

entt::entity SceneInstancedMeshes::FindOwner(const uint32_t index) const {
    assert(index < _count);
    uint32_t first{0};
    const auto found{std::ranges::find_if(_drawn, [&](const DrawnInstances& drawn) {
        first += drawn.Count;
        return index < first;
    })};
    return found->Owner;
}

void SceneInstancedMeshes::_writeInstances(const InstancedMeshes& instanced, const GpuBuffer& instances, const uint32_t firstInstance) {
    _instances.clear();
    for (auto i{0uz}; i < instanced.Meshes.size(); ++i) {
        const auto& mesh{instanced.Meshes[i]};
        for (const auto position : instanced.Positions.subspan(mesh.First, mesh.Count)) {
            _instances.push_back({.WorldPosition = position,
                                  .DrawableID = _drawn[i].DrawableID,
                                  .WorldRotation = {0.f, 0.f, 0.f, 1.f},
                                  .WorldScale = glm::vec3{mesh.Scale},
                                  .HiddenLayers = _drawn[i].HiddenLayers});
        }
    }
    if (!_instances.empty()) {
        instances.Update(firstInstance, _instances);
    }
}

void SceneInstancedMeshes::_dispatch(const InstancedMeshes& instanced, const GpuBuffer& instances, uint32_t firstInstance, const GpuPipeline& shader) const {
    const auto& [positions, previousPositions, alpha, origin]{instanced.PositionsOnGpu};
    assert(positions && previousPositions);
    auto& commands{_device.GetCommands()};
    commands.Use(shader);
    commands.BindStorageBuffer(VE::Bindings::SceneInstanceBinding, instances);
    commands.BindStorageBuffer(VE::Bindings::InstancePositionBinding, *positions);
    commands.BindStorageBuffer(VE::Bindings::InstancePreviousPositionBinding, *previousPositions);
    for (auto i{0uz}; i < instanced.MeshesOnGpu.size(); ++i) {
        const auto& mesh{instanced.MeshesOnGpu[i]};
        const auto& drawn{_drawn[instanced.Meshes.size() + i]};
        commands.SetPushConstants(InstancingConstants{.Origin = origin,
                                                      .Alpha = alpha,
                                                      .Scale = mesh.Scale,
                                                      .FirstPosition = mesh.First,
                                                      .FirstInstance = firstInstance,
                                                      .Count = mesh.Count,
                                                      .DrawableID = drawn.DrawableID,
                                                      .HiddenLayers = drawn.HiddenLayers});
        commands.DispatchFor(mesh.Count);
        firstInstance += mesh.Count;
    }
}
