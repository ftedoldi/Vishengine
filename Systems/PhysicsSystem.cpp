#include "PhysicsSystem.h"

#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Physics/Rope.h"
#include "Core/TransformUtils.h"
#include "Resources/DebugLines.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsSettings.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>

namespace {

constexpr glm::vec3 ConstraintColor{1.f, 0.6f, 0.1f};

constexpr glm::vec3 ParticleColor{0.3f, 0.8f, 1.f};

constexpr glm::vec3 PlaneColor{0.5f, 0.5f, 0.6f};

// The grid drawn on a plane: lines this far apart, as many on each side of its entity.
constexpr float PlaneGridSpacing{1.f};

constexpr int PlaneGridHalfLines{5};

bool IsValid(const Rope& rope) { return rope.Segments > 0 && rope.Length > 0.f && rope.Mass > 0.f && rope.Radius >= 0.f; }

bool IsValid(const LooseParticles& particles) {
    return particles.Counts.x > 0 && particles.Counts.y > 0 && particles.Counts.z > 0 && particles.Radius > 0.f && particles.Mass > 0.f;
}

}

PhysicsSystem::PhysicsSystem(entt::registry& registry) : _registry{registry} {
    _registry.on_destroy<ParticleBody>().connect<&PhysicsSystem::_onBodyDestroyed>(this);
}

PhysicsSystem::~PhysicsSystem() {
    _registry.on_destroy<ParticleBody>().disconnect(this);
}

void PhysicsSystem::_onBodyDestroyed(entt::registry& registry, const entt::entity entity) {
    _destroyedBodies.push_back(registry.get<const ParticleBody>(entity));
}

void PhysicsSystem::Update(entt::registry& registry) {
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    const auto* const foundSettings{registry.ctx().find<const PhysicsSettings>()};
    const auto settings{foundSettings ? *foundSettings : PhysicsSettings{}};
    _solver.SetSettings({.Gravity = settings.Gravity, .Substeps = settings.Substeps, .Restitution = settings.Restitution});

    // A new origin: the particles stay where they are in the world.
    if (settings.Origin != _origin) {
        const auto offset{_origin - settings.Origin};
        _solver.Translate(offset);
        for (auto& position : _previousPositions) {
            position += offset;
        }
        _origin = settings.Origin;
    }

    for (const auto& [particles, constraints] : _destroyedBodies) {
        _solver.RemoveDistanceConstraints(constraints);
        _solver.RemoveParticles(particles);
    }
    _destroyedBodies.clear();

    _makeRopes(registry);
    _makeLooseParticles(registry);
    _placePlanes(registry);

    const auto steps{frameTime ? frameTime->FixedSteps : 0u};
    for (uint32_t step{0}; step < steps; ++step) {
        if (step + 1 == steps) {
            std::ranges::copy(_solver.GetPositions(), _previousPositions.begin());
        }
        _moveAnchors(registry);
        _solver.Step(frameTime->FixedStepSeconds);
    }

    if (settings.DrawDebugLines) {
        _drawDebugLines(registry, frameTime ? frameTime->FixedStepAlpha : 1.f);
    }
}

void PhysicsSystem::_makeRopes(entt::registry& registry) {
    for (const auto entity : registry.view<const Rope>(entt::exclude<ParticleBody>)) {
        const auto& rope{registry.get<const Rope>(entity)};
        if (!IsValid(rope) || !registry.all_of<RelativeTransform>(entity)) {
            continue;
        }
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        const auto segmentLength{rope.Length / static_cast<float>(rope.Segments)};
        const auto direction{world.Rotation * glm::vec3{1.f, 0.f, 0.f}};

        _bodyPositions.clear();
        _bodyInverseMasses.clear();
        _bodyConstraints.clear();
        for (uint32_t i{0}; i <= rope.Segments; ++i) {
            _bodyPositions.push_back(world.Position + direction * (segmentLength * static_cast<float>(i)));
            // The first one hangs from the entity; the mass is shared by the others.
            _bodyInverseMasses.push_back(i == 0 ? 0.f : static_cast<float>(rope.Segments) / rope.Mass);
            if (i > 0) {
                _bodyConstraints.push_back({.First = i - 1, .Second = i, .RestLength = segmentLength, .Compliance = rope.Compliance});
            }
        }
        // Its own segments overlap where they meet: they do not collide with each other.
        _addBody(registry, entity, _bodyPositions, _bodyInverseMasses, {.Radius = rope.Radius, .WithEachOther = false}, _bodyConstraints);
    }
}

void PhysicsSystem::_makeLooseParticles(entt::registry& registry) {
    for (const auto entity : registry.view<const LooseParticles>(entt::exclude<ParticleBody>)) {
        const auto& loose{registry.get<const LooseParticles>(entity)};
        if (!IsValid(loose) || !registry.all_of<RelativeTransform>(entity)) {
            continue;
        }
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        // A little apart, so that they do not start in contact.
        const auto spacing{2.2f * loose.Radius};
        const auto center{(glm::vec3{loose.Counts} - 1.f) * 0.5f};

        _bodyPositions.clear();
        for (uint32_t x{0}; x < loose.Counts.x; ++x) {
            for (uint32_t y{0}; y < loose.Counts.y; ++y) {
                for (uint32_t z{0}; z < loose.Counts.z; ++z) {
                    _bodyPositions.push_back(world.Position + world.Rotation * ((glm::vec3{x, y, z} - center) * spacing));
                }
            }
        }
        _bodyInverseMasses.assign(_bodyPositions.size(), 1.f / loose.Mass);
        _addBody(registry, entity, _bodyPositions, _bodyInverseMasses, {.Radius = loose.Radius, .WithEachOther = true}, {});
    }
}

void PhysicsSystem::_addBody(entt::registry& registry, const entt::entity entity, const std::span<const glm::vec3> positions,
                             const std::span<const float> inverseMasses, const ParticleCollision collision,
                             const std::span<const DistanceConstraint> constraints) {
    // In the space of the solver.
    std::vector<glm::vec3> solverPositions(positions.size());
    std::ranges::transform(positions, solverPositions.begin(), [this](const glm::vec3 position) { return position - _origin; });
    const auto particles{_solver.AddParticles(solverPositions, inverseMasses, collision)};

    std::vector<DistanceConstraint> solverConstraints(constraints.begin(), constraints.end());
    for (auto& constraint : solverConstraints) {
        constraint.First += particles.First;
        constraint.Second += particles.First;
    }
    registry.emplace<ParticleBody>(entity, particles, _solver.AddDistanceConstraints(solverConstraints));

    // Nothing before: it is drawn where it is.
    _previousPositions.resize(_solver.GetParticleCount());
    std::copy_n(_solver.GetPositions().begin() + particles.First, particles.Count, _previousPositions.begin() + particles.First);
}

void PhysicsSystem::_placePlanes(const entt::registry& registry) {
    _planes.clear();
    _planeEntities.clear();
    for (const auto entity : registry.view<const PlaneCollider, const RelativeTransform>()) {
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        const auto normal{glm::normalize(world.Rotation * glm::vec3{0.f, 1.f, 0.f})};
        _planes.push_back({.Normal = normal, .Distance = -glm::dot(normal, world.Position - _origin)});
        _planeEntities.push_back(entity);
    }
    _solver.SetPlanes(_planes);
}

void PhysicsSystem::_moveAnchors(const entt::registry& registry) {
    registry.view<const Rope, const ParticleBody>().each([&](const entt::entity entity, const Rope&, const ParticleBody& body) {
        if (registry.all_of<RelativeTransform>(entity)) {
            _solver.MoveFixedParticle(body.Particles.First, TransformUtils::ComputeWorldTransform(registry, entity).Position - _origin);
        }
    });
}

void PhysicsSystem::_drawDebugLines(entt::registry& registry, const float alpha) const {
    auto* const debugLines{registry.ctx().find<DebugLines>()};
    if (!debugLines) {
        return;
    }
    const auto positions{_solver.GetPositions()};
    const auto radii{_solver.GetRadii()};
    const auto constraints{_solver.GetDistanceConstraints()};
    const auto drawnAt{[&](const uint32_t particle) { return glm::mix(_previousPositions[particle], positions[particle], alpha) + _origin; }};
    registry.view<const ParticleBody>().each([&](const ParticleBody& body) {
        for (auto i{body.Constraints.First}; i < body.Constraints.First + body.Constraints.Count; ++i) {
            debugLines->Add(drawnAt(constraints[i].First), drawnAt(constraints[i].Second), ConstraintColor);
        }
        // A cross as large as the sphere of each particle that collides.
        for (auto i{body.Particles.First}; i < body.Particles.First + body.Particles.Count; ++i) {
            if (radii[i] > 0.f) {
                const auto center{drawnAt(i)};
                for (const auto axis : {glm::vec3{1.f, 0.f, 0.f}, glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, 0.f, 1.f}}) {
                    debugLines->Add(center - axis * radii[i], center + axis * radii[i], ParticleColor);
                }
            }
        }
    });

    // A grid on each plane, around its entity.
    for (auto plane{0uz}; plane < _planeEntities.size(); ++plane) {
        const auto world{TransformUtils::ComputeWorldTransform(registry, _planeEntities[plane])};
        const auto right{world.Rotation * glm::vec3{1.f, 0.f, 0.f}};
        const auto forward{world.Rotation * glm::vec3{0.f, 0.f, 1.f}};
        constexpr auto halfSize{PlaneGridSpacing * static_cast<float>(PlaneGridHalfLines)};
        for (auto line{-PlaneGridHalfLines}; line <= PlaneGridHalfLines; ++line) {
            const auto offset{PlaneGridSpacing * static_cast<float>(line)};
            debugLines->Add(world.Position + right * offset - forward * halfSize, world.Position + right * offset + forward * halfSize, PlaneColor);
            debugLines->Add(world.Position + forward * offset - right * halfSize, world.Position + forward * offset + right * halfSize, PlaneColor);
        }
    }
}
