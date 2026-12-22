#include "PhysicsEffectsSystem.h"

#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Core/Physics/SolverUtils.h"
#include "Core/TransformUtils.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"

#include <cstdint>

PhysicsEffectsSystem::PhysicsEffectsSystem(entt::registry& registry, GpuParticleSolver& solver) : _registry{registry}, _changes{registry}, _solver{solver} {
    _registry.on_destroy<EffectBody>().connect<&PhysicsEffectsSystem::_onBodyDestroyed>(this);
}

PhysicsEffectsSystem::~PhysicsEffectsSystem() {
    // It names the buffers of the solver.
    if (auto* const state{_registry.ctx().find<PhysicsEffectsState>()}) {
        *state = {};
    }
    _registry.on_destroy<EffectBody>().disconnect(this);
}

void PhysicsEffectsSystem::Update(entt::registry& registry) {
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    const auto* const foundSettings{registry.ctx().find<const PhysicsSettings>()};
    const auto settings{foundSettings ? *foundSettings : PhysicsSettings{}};
    _solver.SetSettings(VE::SolverUtils::MakeSettings(settings, settings.Substeps));
    _moveOrigin(settings.Origin);
    _removeObjects(registry);
    _makeObjects(registry);

    // Without the simulation there are no colliders.
    const auto* const published{registry.ctx().find<const PhysicsColliders>()};
    const auto colliders{published ? *published : PhysicsColliders{}};
    VE::SolverUtils::MoveColliders(_solver, colliders);

    const auto steps{frameTime ? frameTime->FixedSteps : 0u};
    for (uint32_t step{0}; step < steps; ++step) {
        VE::SolverUtils::PrepareStep(_solver, _objects, registry, settings, colliders.Targets);
        _solver.Step(frameTime->FixedStepSeconds);
    }
    _writeState(registry, frameTime ? frameTime->FixedStepAlpha : 1.f);
}

void PhysicsEffectsSystem::_onBodyDestroyed(entt::registry& registry, const entt::entity entity) {
    _destroyed.push_back(registry.get<const EffectBody>(entity));
}

void PhysicsEffectsSystem::_moveOrigin(const glm::vec3 origin) {
    if (origin == _origin) {
        return;
    }
    const auto offset{_origin - origin};
    _solver.Translate(offset);
    _objects.Translate(offset);
    _origin = origin;
}

void PhysicsEffectsSystem::_removeObjects(entt::registry& registry) {
    // Their particles are no longer what the description says. Made again after this, if it still has one.
    for (const auto entity : _changes.Take()) {
        if (registry.valid(entity)) {
            registry.remove<EffectBody>(entity);
        }
    }
    VE::SolverUtils::RemoveObjects(_solver, _objects, _destroyed);
    _destroyed.clear();
}

void PhysicsEffectsSystem::_makeObjects(entt::registry& registry) {
    for (const auto entity : registry.view<const Rope, const RelativeTransform, const PhysicsEffectTag>(entt::exclude<EffectBody>)) {
        _makeObject(registry, entity, VE::ParticleShapes::Make(registry.get<const Rope>(entity)));
    }
    for (const auto entity : registry.view<const Cloth, const RelativeTransform, const PhysicsEffectTag>(entt::exclude<EffectBody>)) {
        _makeObject(registry, entity, VE::ParticleShapes::Make(registry.get<const Cloth>(entity)));
    }
    for (const auto entity : registry.view<const LooseParticles, const RelativeTransform, const PhysicsEffectTag>(entt::exclude<EffectBody>)) {
        _makeObject(registry, entity, VE::ParticleShapes::Make(registry.get<const LooseParticles>(entity)));
    }
}

void PhysicsEffectsSystem::_makeObject(entt::registry& registry, const entt::entity entity, const std::optional<ParticleShape>& shape) {
    if (!shape) {
        return;
    }
    const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
    registry.emplace<EffectBody>(entity, VE::SolverUtils::AddObject<EffectBody>(_solver, _objects, entity, *shape, world, _origin));
}

void PhysicsEffectsSystem::_writeState(entt::registry& registry, const float alpha) const {
    auto* const state{registry.ctx().find<PhysicsEffectsState>()};
    if (!state) {
        return;
    }
    *state = {};
    if (_solver.GetParticleCount() == 0) {
        return;
    }
    *state = {.PositionBuffer = &_solver.GetPositionBuffer(),
              .PreviousPositionBuffer = &_solver.GetPreviousPositionBuffer(),
              .RadiusBuffer = &_solver.GetVelocityBuffer(),
              .ConstraintBuffer = &_solver.GetDrawnConstraintBuffer(),
              .ParticleCount = static_cast<uint32_t>(_solver.GetParticleCount()),
              .ConstraintCount = static_cast<uint32_t>(_solver.GetDistanceConstraints().size()),
              .Alpha = alpha,
              .Origin = _origin};
}
