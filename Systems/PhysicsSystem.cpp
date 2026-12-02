#include "PhysicsSystem.h"

#include "Components/Physics/Rope.h"
#include "Core/TransformUtils.h"
#include "Resources/DebugLines.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsSettings.h"

#include <glm/common.hpp>

#include <algorithm>

namespace {

constexpr glm::vec3 ConstraintColor{1.f, 0.6f, 0.1f};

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
    _solver.SetSettings({.Gravity = settings.Gravity, .Substeps = settings.Substeps});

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

    const auto steps{frameTime ? frameTime->FixedSteps : 0u};
    for (uint32_t step{0}; step < steps; ++step) {
        if (step + 1 == steps) {
            std::ranges::copy(_solver.GetPositions(), _previousPositions.begin());
        }
        _moveAnchors(registry);
        _solver.Step(frameTime->FixedStepSeconds);
    }

    if (settings.DrawConstraints) {
        _drawConstraints(registry, frameTime ? frameTime->FixedStepAlpha : 1.f);
    }
}

void PhysicsSystem::_makeRopes(entt::registry& registry) {
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    std::vector<DistanceConstraint> constraints{};
    for (const auto entity : registry.view<const Rope>(entt::exclude<ParticleBody>)) {
        const auto& rope{registry.get<const Rope>(entity)};
        if (rope.Segments == 0 || !(rope.Length > 0.f) || !(rope.Mass > 0.f) || !registry.all_of<RelativeTransform>(entity)) {
            continue;
        }
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        const auto segmentLength{rope.Length / static_cast<float>(rope.Segments)};
        const auto direction{world.Rotation * glm::vec3{1.f, 0.f, 0.f}};

        positions.clear();
        inverseMasses.clear();
        for (uint32_t i{0}; i <= rope.Segments; ++i) {
            positions.push_back(world.Position + direction * (segmentLength * static_cast<float>(i)) - _origin);
            // The first one hangs from the entity; the mass is shared by the others.
            inverseMasses.push_back(i == 0 ? 0.f : static_cast<float>(rope.Segments) / rope.Mass);
        }
        const auto particles{_solver.AddParticles(positions, inverseMasses)};

        constraints.clear();
        for (uint32_t i{0}; i < rope.Segments; ++i) {
            constraints.push_back({.First = particles.First + i, .Second = particles.First + i + 1, .RestLength = segmentLength, .Compliance = rope.Compliance});
        }
        registry.emplace<ParticleBody>(entity, particles, _solver.AddDistanceConstraints(constraints));

        // Nothing before: it is drawn where it is.
        _previousPositions.resize(_solver.GetParticleCount());
        std::copy_n(_solver.GetPositions().begin() + particles.First, particles.Count, _previousPositions.begin() + particles.First);
    }
}

void PhysicsSystem::_moveAnchors(const entt::registry& registry) {
    registry.view<const Rope, const ParticleBody>().each([&](const entt::entity entity, const Rope&, const ParticleBody& body) {
        if (registry.all_of<RelativeTransform>(entity)) {
            _solver.MoveFixedParticle(body.Particles.First, TransformUtils::ComputeWorldTransform(registry, entity).Position - _origin);
        }
    });
}

void PhysicsSystem::_drawConstraints(entt::registry& registry, const float alpha) const {
    auto* const debugLines{registry.ctx().find<DebugLines>()};
    if (!debugLines) {
        return;
    }
    const auto positions{_solver.GetPositions()};
    const auto constraints{_solver.GetDistanceConstraints()};
    const auto drawnAt{[&](const uint32_t particle) { return glm::mix(_previousPositions[particle], positions[particle], alpha) + _origin; }};
    registry.view<const ParticleBody>().each([&](const ParticleBody& body) {
        for (auto i{body.Constraints.First}; i < body.Constraints.First + body.Constraints.Count; ++i) {
            debugLines->Add(drawnAt(constraints[i].First), drawnAt(constraints[i].Second), ConstraintColor);
        }
    });
}
