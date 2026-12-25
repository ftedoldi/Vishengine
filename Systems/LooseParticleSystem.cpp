#include "LooseParticleSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshShapes.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Physics/LooseParticles.h"
#include "Resources/DrawnParticles.h"
#include "Resources/InstancedMeshes.h"
#include "Resources/PhysicsEffectsState.h"

#include <algorithm>
#include <limits>

namespace {

// Light stone.
constexpr MaterialAsset ParticleMaterial{.ColorDiffuse = {0.5f, 0.46f, 0.4f, 1.f}, .ColorSpecular = glm::vec3{0.02f}};

// How round the spheres are, for objects of so many particles.
struct SphereDetail {
    uint32_t Segments{};
    uint32_t Rings{};
    uint32_t MostParticles{};
};

constexpr std::array SphereDetails{SphereDetail{.Segments = 32, .Rings = 16, .MostParticles = 1000},
                                   SphereDetail{.Segments = 16, .Rings = 8, .MostParticles = 10000},
                                   SphereDetail{.Segments = 8, .Rings = 6, .MostParticles = std::numeric_limits<uint32_t>::max()}};

}

LooseParticleSystem::LooseParticleSystem(MeshStore& meshes, MaterialStore& materials) : _meshes{meshes}, _material{materials, materials.FindOrAdd(ParticleMaterial)} {}

void LooseParticleSystem::Update(entt::registry& registry) {
    auto* const instanced{registry.ctx().find<InstancedMeshes>()};
    if (!instanced) {
        return;
    }
    // Written from scratch, in the same memory.
    instanced->Meshes.clear();
    instanced->MeshesOnGpu.clear();
    instanced->Positions = {};
    instanced->PositionsOnGpu = {};
    if (const auto* const drawn{registry.ctx().find<const DrawnParticles>()}) {
        instanced->Positions = drawn->Positions;
        for (const auto& [entity, first, count] : drawn->Objects) {
            const auto* const particles{registry.valid(entity) ? registry.try_get<const LooseParticles>(entity) : nullptr};
            if (!particles) {
                continue;
            }
            instanced->Meshes.push_back({.Owner = entity, .Mesh = _findSphere(count), .Material = _material.Get(), .Scale = particles->Radius, .First = first, .Count = count});
        }
    }
    const auto* const effects{registry.ctx().find<const PhysicsEffectsState>()};
    if (!effects || !effects->PositionBuffer) {
        return;
    }
    instanced->PositionsOnGpu = {.Positions = effects->PositionBuffer, .PreviousPositions = effects->PreviousPositionBuffer, .Alpha = effects->Alpha, .Origin = effects->Origin};
    for (const auto [entity, particles, body] : registry.view<const LooseParticles, const EffectBody>().each()) {
        const auto [first, count]{body.Particles};
        instanced->MeshesOnGpu.push_back({.Owner = entity, .Mesh = _findSphere(count), .Material = _material.Get(), .Scale = particles.Radius, .First = first, .Count = count});
    }
}

Handle<MeshAsset> LooseParticleSystem::_findSphere(const uint32_t particleCount) {
    const auto detail{std::ranges::find_if(SphereDetails, [&](const SphereDetail& candidate) { return particleCount <= candidate.MostParticles; })};
    auto& sphere{_spheres[static_cast<std::size_t>(detail - SphereDetails.begin())]};
    if (!sphere.Get()) {
        sphere = HeldMesh{_meshes, _meshes.Add(MeshShapes::MakeSphere(1.f, detail->Segments, detail->Rings))};
    }
    return sphere.Get();
}
