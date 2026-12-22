#include "PhysicsSystem.h"

#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Core/Physics/SolverUtils.h"
#include "Core/TransformUtils.h"
#include "Resources/ClothShapes.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsSettings.h"

#include <glm/common.hpp>

#include <algorithm>
#include <cstdint>

PhysicsSystem::PhysicsSystem(entt::registry& registry, const MeshStore* const meshes) : _registry{registry}, _changes{registry}, _colliders{meshes} {
    _registry.on_destroy<ParticleBody>().connect<&PhysicsSystem::_onBodyDestroyed>(this);
}

PhysicsSystem::~PhysicsSystem() {
    // Their spans point into this system.
    if (auto* const state{_registry.ctx().find<PhysicsState>()}) {
        *state = {};
    }
    if (auto* const colliders{_registry.ctx().find<PhysicsColliders>()}) {
        *colliders = {};
    }
    _registry.on_destroy<ParticleBody>().disconnect(this);
}

void PhysicsSystem::Update(entt::registry& registry) {
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    const auto* const foundSettings{registry.ctx().find<const PhysicsSettings>()};
    const auto settings{foundSettings ? *foundSettings : PhysicsSettings{}};
    _solver.SetSettings(VE::SolverUtils::MakeSettings(settings, settings.Substeps));
    _moveOrigin(settings.Origin);
    _removeObjects(registry);
    _makeObjects(registry);

    const auto colliders{_colliders.Gather(registry, _origin, {.Planes = _solver.GetPlanes(), .Solids = _solver.GetSolids()})};
    VE::SolverUtils::MoveColliders(_solver, colliders);
    if (auto* const published{registry.ctx().find<PhysicsColliders>()}) {
        *published = colliders;
    }

    const auto steps{frameTime ? frameTime->FixedSteps : 0u};
    for (uint32_t step{0}; step < steps; ++step) {
        // Before the previous positions are kept: what is carried is not seen on its way.
        VE::SolverUtils::PrepareStep(_solver, _objects, registry, settings, colliders.Targets);
        if (step + 1 == steps) {
            std::ranges::copy(_solver.GetPositions(), _previousPositions.begin());
        }
        _solver.Step(frameTime->FixedStepSeconds);
    }

    const PhysicsState state{.Positions = _solver.GetPositions(),
                             .PreviousPositions = _previousPositions,
                             .Radii = _solver.GetRadii(),
                             .Constraints = _solver.GetDistanceConstraints(),
                             .Alpha = frameTime ? frameTime->FixedStepAlpha : 1.f,
                             .Origin = _origin};
    _writeClothShapes(registry, state);
    if (auto* const published{registry.ctx().find<PhysicsState>()}) {
        *published = state;
    }
}

const ParticleSolver& PhysicsSystem::GetSolver() const {
    return _solver;
}

void PhysicsSystem::_onBodyDestroyed(entt::registry& registry, const entt::entity entity) {
    _destroyed.push_back(registry.get<const ParticleBody>(entity));
}

void PhysicsSystem::_moveOrigin(const glm::vec3 origin) {
    if (origin == _origin) {
        return;
    }
    const auto offset{_origin - origin};
    _solver.Translate(offset);
    _objects.Translate(offset);
    for (auto& position : _previousPositions) {
        position += offset;
    }
    _origin = origin;
}

void PhysicsSystem::_removeObjects(entt::registry& registry) {
    // Their particles are no longer what the description says. Made again after this, if it still has one.
    for (const auto entity : _changes.Take()) {
        if (registry.valid(entity)) {
            registry.remove<ParticleBody>(entity);
        }
    }
    VE::SolverUtils::RemoveObjects(_solver, _objects, _destroyed);
    _destroyed.clear();
}

void PhysicsSystem::_makeObjects(entt::registry& registry) {
    for (const auto entity : registry.view<const Rope, const RelativeTransform>(entt::exclude<ParticleBody, PhysicsEffectTag>)) {
        _makeObject(registry, entity, VE::ParticleShapes::Make(registry.get<const Rope>(entity)));
    }
    for (const auto entity : registry.view<const Cloth, const RelativeTransform>(entt::exclude<ParticleBody, PhysicsEffectTag>)) {
        _makeObject(registry, entity, VE::ParticleShapes::Make(registry.get<const Cloth>(entity)));
    }
    for (const auto entity : registry.view<const LooseParticles, const RelativeTransform>(entt::exclude<ParticleBody, PhysicsEffectTag>)) {
        _makeObject(registry, entity, VE::ParticleShapes::Make(registry.get<const LooseParticles>(entity)));
    }
}

void PhysicsSystem::_makeObject(entt::registry& registry, const entt::entity entity, const std::optional<ParticleShape>& shape) {
    if (!shape) {
        return;
    }
    const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
    const auto body{VE::SolverUtils::AddObject<ParticleBody>(_solver, _objects, entity, *shape, world, _origin)};
    registry.emplace<ParticleBody>(entity, body);
    // Nothing before: it is drawn where it is.
    const auto [first, count]{body.Particles};
    _previousPositions.resize(_solver.GetParticleCount());
    std::ranges::copy(_solver.GetPositions().subspan(first, count), _previousPositions.begin() + first);
}

void PhysicsSystem::_writeClothShapes(entt::registry& registry, const PhysicsState& state) const {
    auto* const shapes{registry.ctx().find<ClothShapes>()};
    if (!shapes) {
        return;
    }
    shapes->Shapes.clear();
    shapes->Positions.clear();
    registry.view<const Cloth, const ParticleBody>().each([&](const entt::entity entity, const Cloth&, const ParticleBody& body) {
        const auto [first, count]{body.Particles};
        shapes->Shapes.push_back({.Entity = entity, .First = static_cast<uint32_t>(shapes->Positions.size()), .Count = count});
        for (auto i{first}; i < first + count; ++i) {
            shapes->Positions.push_back(glm::mix(state.PreviousPositions[i], state.Positions[i], state.Alpha) + state.Origin);
        }
    });
}
