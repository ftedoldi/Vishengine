#include "ParticleObjects.h"

#include "Components/Transforms/RelativeTransform.h"
#include "Core/TransformUtils.h"
#include "Math/Rotation.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>

namespace {

// Of what its particles may go in a step: the rest of what the entity did teleports the object as a whole.
constexpr float HeldTravelShare{0.25f};

// How much further from its fixed particles than at rest a particle may be.
constexpr float HeldStretch{1.25f};

}

#pragma region Objects

void ParticleObjects::Add(const entt::entity entity, const ParticleShape& shape, const ParticleRange particles, const Transform& world,
                          const glm::vec3 origin) {
    auto reach{0.f};
    auto extent{0.f};
    auto hasFixedParticles{false};
    for (uint32_t i{0}; i < particles.Count; ++i) {
        const auto distance{glm::length(shape.Positions[i])};
        extent = std::max(extent, distance);
        // An assigned 0, never a computed one.
        if (shape.InverseMasses[i] == 0.f) {
            _fixedParticles.push_back(
                {.Entity = entity, .Particle = particles.First + i, .LocalPosition = shape.Positions[i], .Radius = shape.Collision.Radius});
            reach = std::max(reach, distance);
            hasFixedParticles = true;
        }
    }
    const auto selfDistance{shape.Collision.SelfDistance};
    if (selfDistance <= 0.f) {
        return;
    }
    if (hasFixedParticles) {
        _held.push_back({.Entity = entity,
                         .Particles = particles,
                         .SelfDistance = selfDistance,
                         .Reach = reach,
                         .Extent = extent,
                         .Position = world.Position - origin,
                         .Rotation = world.Rotation});
    } else {
        _free.push_back({.FirstParticle = particles.First, .SelfDistance = selfDistance});
    }
}

void ParticleObjects::Remove(const ParticleRange particles) {
    std::erase_if(_fixedParticles, [&](const FixedParticle& fixedParticle) { return particles.Contains(fixedParticle.Particle); });
    std::erase_if(_held, [&](const HeldObject& held) { return held.Particles.First == particles.First; });
    std::erase_if(_free, [&](const FreeObject& free) { return free.FirstParticle == particles.First; });
}

void ParticleObjects::Translate(const glm::vec3 offset) {
    for (auto& held : _held) {
        held.Position += offset;
    }
}

#pragma endregion

#pragma region Steps

uint32_t ParticleObjects::FindSubsteps(const entt::registry& registry, const PhysicsSettings& settings, const ColliderSet& starts,
                                       const ColliderSet& targets) {
    if (settings.MaxSubsteps <= settings.Substeps || (_held.empty() && _free.empty())) {
        return settings.Substeps;
    }
    _travel.Set(starts, targets);
    if (!_travel.IsAnyMoving()) {
        return settings.Substeps;
    }

    // In how many substeps the fastest collider goes no further than the particles of each object may.
    auto substeps{static_cast<float>(settings.Substeps)};
    for (const auto& held : _held) {
        // Where its entity was and around where it is going, as far as its particles reach.
        auto radius{held.Reach + HeldStretch * (held.Extent + held.Reach) + held.SelfDistance};
        if (registry.valid(held.Entity) && registry.all_of<RelativeTransform>(held.Entity)) {
            radius += glm::distance(TransformUtils::ComputeWorldTransform(registry, held.Entity).Position - settings.Origin, held.Position);
        }
        substeps = std::max(substeps, _travel.FindNear(held.Position, radius) / (VE::Particle::SelfTravelShare * held.SelfDistance));
    }
    // They may be anywhere.
    const auto furthest{_travel.FindFurthest()};
    for (const auto& free : _free) {
        substeps = std::max(substeps, furthest / (VE::Particle::SelfTravelShare * free.SelfDistance));
    }
    return static_cast<uint32_t>(std::min(std::ceil(substeps), static_cast<float>(settings.MaxSubsteps)));
}

ObjectMoves ParticleObjects::FindMoves(const entt::registry& registry, const ColliderSet& colliders, const glm::vec3 origin, const uint32_t substeps) {
    _teleports.clear();
    _fixedParticleTargets.clear();
    auto held{_held.begin()};
    for (auto first{_fixedParticles.begin()}; first != _fixedParticles.end();) {
        const auto entity{first->Entity};
        const auto last{std::find_if(first, _fixedParticles.end(), [entity](const FixedParticle& fixedParticle) { return fixedParticle.Entity != entity; })};
        const auto isHeld{held != _held.end() && held->Entity == entity};
        if (registry.valid(entity) && registry.all_of<RelativeTransform>(entity)) {
            const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
            const auto depenetration{_moveFixedParticles({first, last}, colliders, world, origin)};
            if (isHeld) {
                _teleport(*held, world.Position - origin + depenetration, world.Rotation, substeps);
            }
        }
        if (isHeld) {
            ++held;
        }
        first = last;
    }
    assert(held == _held.end());
    return {.Teleports = _teleports, .FixedParticles = _fixedParticleTargets};
}

glm::vec3 ParticleObjects::_moveFixedParticles(const std::span<const FixedParticle> fixedParticles, const ColliderSet& colliders, const Transform& world, const glm::vec3 origin) {
    _wantedPositions.clear();
    for (const auto& fixedParticle : fixedParticles) {
        _wantedPositions.push_back(world.Position + world.Rotation * fixedParticle.LocalPosition - origin);
    }
    // Where their entity is, or as near as they can be out of the colliders.
    const auto radius{fixedParticles.front().Radius};
    const auto depenetration{radius > 0.f ? FindDepenetration(colliders, _wantedPositions, radius) : glm::vec3{0.f}};
    for (auto i{0uz}; i < fixedParticles.size(); ++i) {
        _fixedParticleTargets.push_back({.Particle = fixedParticles[i].Particle, .Position = _wantedPositions[i] + depenetration});
    }
    return depenetration;
}

void ParticleObjects::_teleport(HeldObject& held, const glm::vec3 position, const glm::quat rotation, const uint32_t substeps) {
    const auto moved{position - held.Position};
    // What turns the entity from how it was to how it is.
    const auto turned{glm::normalize(Math::FindRelativeRotation(held.Rotation, rotation))};
    // How far the furthest fixed particle goes, at the most.
    const auto furthest{glm::length(moved) + 2.f * glm::length(glm::vec3{turned.x, turned.y, turned.z}) * held.Reach};
    const auto followed{HeldTravelShare * VE::Particle::SelfTravelShare * held.SelfDistance * static_cast<float>(substeps)};
    if (furthest > followed) {
        // Teleported as a whole by the first part; the fixed particles do the rest.
        const auto teleported{1.f - followed / furthest};
        _teleports.push_back({.Particles = held.Particles,
                              .Pivot = held.Position,
                              .Rotation = glm::slerp(glm::quat{0.f, 0.f, 0.f, 1.f}, turned, teleported),
                              .Translation = moved * teleported});
    }
    held.Position = position;
    held.Rotation = rotation;
}

#pragma endregion
