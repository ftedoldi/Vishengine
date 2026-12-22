#include "PhysicsEffectsSystem.h"

#include "Components/Physics/PhysicsEffectTag.h"
#include "Coordinates/Transform.h"
#include "Core/Physics/ParticleShapes.h"
#include "Core/Physics/SolverUtils.h"
#include "Resources/FrameTime.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"

#include <cstdint>

PhysicsEffectsSystem::PhysicsEffectsSystem(entt::registry& registry, GpuParticleSolver& solver) : _registry{registry}, _staleBodies{registry}, _solver{solver} {}

PhysicsEffectsSystem::~PhysicsEffectsSystem() {
    // It names the buffers of the solver.
    if (auto* const state{_registry.ctx().find<PhysicsEffectsState>()}) {
        *state = {};
    }
}

void PhysicsEffectsSystem::Update(entt::registry& registry) {
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    const auto* const foundSettings{registry.ctx().find<const PhysicsSettings>()};
    const auto settings{foundSettings ? *foundSettings : PhysicsSettings{}};
    _solver.SetSettings(VE::SolverUtils::MakeSettings(settings, settings.Substeps));
    _moveOrigin(settings.Origin);
    VE::SolverUtils::RemoveObjects(_solver, _objects, _staleBodies.Take());
    VE::SolverUtils::ForEachNewObject(registry, entt::get<const PhysicsEffectTag>, entt::exclude<EffectBody>,
                                      [&](const entt::entity entity, const ParticleShape& shape, const Transform& world) {
                                          registry.emplace<EffectBody>(entity, VE::SolverUtils::AddObject<EffectBody>(_solver, _objects, entity, shape, world, _origin));
                                      });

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

void PhysicsEffectsSystem::_moveOrigin(const glm::vec3 origin) {
    if (origin == _origin) {
        return;
    }
    const auto offset{_origin - origin};
    _solver.Translate(offset);
    _objects.Translate(offset);
    _origin = origin;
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
