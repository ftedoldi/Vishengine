#include "ParticleObjects.h"

#include "Components/Transforms/RelativeTransform.h"
#include "Core/TransformUtils.h"
#include "Physics/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>

namespace {

// Of what its particles may go in a step: the rest of what the entity did carries the object as a whole.
constexpr float HeldTravelShare{0.25f};

// How much further from its anchors than at rest a particle may be.
constexpr float HeldStretch{1.25f};

}

#pragma region Objects

void ParticleObjects::Add(const entt::entity entity, const ParticleShape& shape, const ParticleRange particles, const Transform& world,
                          const glm::vec3 origin) {
    auto reach{0.f};
    auto extent{0.f};
    auto hasAnchors{false};
    for (uint32_t i{0}; i < particles.Count; ++i) {
        const auto distance{glm::length(shape.Positions[i])};
        extent = std::max(extent, distance);
        // An assigned 0, never a computed one.
        if (shape.InverseMasses[i] == 0.f) {
            _anchors.push_back(
                {.Entity = entity, .Particle = particles.First + i, .LocalPosition = shape.Positions[i], .Radius = shape.Collision.Radius});
            reach = std::max(reach, distance);
            hasAnchors = true;
        }
    }
    const auto selfDistance{shape.Collision.SelfDistance};
    if (selfDistance <= 0.f) {
        return;
    }
    if (hasAnchors) {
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
    std::erase_if(_anchors, [&](const Anchor& anchor) {
        return anchor.Particle >= particles.First && anchor.Particle < particles.First + particles.Count;
    });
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
    _carries.clear();
    _anchorMoves.clear();
    auto held{_held.begin()};
    for (auto first{_anchors.begin()}; first != _anchors.end();) {
        const auto entity{first->Entity};
        const auto last{std::find_if(first, _anchors.end(), [entity](const Anchor& anchor) { return anchor.Entity != entity; })};
        const auto isHeld{held != _held.end() && held->Entity == entity};
        if (registry.valid(entity) && registry.all_of<RelativeTransform>(entity)) {
            const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
            const auto wayOut{_moveAnchors({first, last}, colliders, world, origin)};
            if (isHeld) {
                _carry(*held, world.Position - origin + wayOut, world.Rotation, substeps);
            }
        }
        if (isHeld) {
            ++held;
        }
        first = last;
    }
    assert(held == _held.end());
    return {.Carries = _carries, .Anchors = _anchorMoves};
}

glm::vec3 ParticleObjects::_moveAnchors(const std::span<const Anchor> anchors, const ColliderSet& colliders, const Transform& world, const glm::vec3 origin) {
    _anchorTargets.clear();
    for (const auto& anchor : anchors) {
        _anchorTargets.push_back(world.Position + world.Rotation * anchor.LocalPosition - origin);
    }
    // Where their entity is, or as near as they can be out of the colliders.
    const auto radius{anchors.front().Radius};
    const auto wayOut{radius > 0.f ? FindWayOut(colliders, _anchorTargets, radius) : glm::vec3{0.f}};
    for (auto i{0uz}; i < anchors.size(); ++i) {
        _anchorMoves.push_back({.Particle = anchors[i].Particle, .Position = _anchorTargets[i] + wayOut});
    }
    return wayOut;
}

void ParticleObjects::_carry(HeldObject& held, const glm::vec3 position, const glm::quat rotation, const uint32_t substeps) {
    const auto moved{position - held.Position};
    // What turns the entity from how it was to how it is, the short way around.
    auto turned{glm::normalize(rotation * glm::conjugate(held.Rotation))};
    if (turned.w < 0.f) {
        turned = -turned;
    }
    // How far the furthest anchor goes, at the most.
    const auto furthest{glm::length(moved) + 2.f * glm::length(glm::vec3{turned.x, turned.y, turned.z}) * held.Reach};
    const auto followed{HeldTravelShare * VE::Particle::SelfTravelShare * held.SelfDistance * static_cast<float>(substeps)};
    if (furthest > followed) {
        // Carried as a whole by the first part; the anchors do the rest.
        const auto carried{1.f - followed / furthest};
        _carries.push_back({.Particles = held.Particles,
                            .Pivot = held.Position,
                            .Rotation = glm::slerp(glm::quat{0.f, 0.f, 0.f, 1.f}, turned, carried),
                            .Translation = moved * carried});
    }
    held.Position = position;
    held.Rotation = rotation;
}

#pragma endregion
