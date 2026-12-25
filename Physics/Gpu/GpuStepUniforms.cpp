#include "GpuStepUniforms.h"

#include "Physics/Particles/GravityLimits.h"

namespace {

// Of VE::Particle::DepenetrationSubsteps, for the overlaps between particles. See Docs/Physics.md.
constexpr float PairDepenetrationShare{0.25f};

}

GpuStepUniforms MakeStepUniforms(const ParticleSolverSettings& settings, const float deltaSeconds) {
    const float substepSeconds{deltaSeconds / static_cast<float>(settings.Substeps)};
    const float maxDepenetrationMotion{VE::GravityLimits::FindMaxDepenetrationMotion(settings.Gravity, substepSeconds)};
    return {.Gravity = settings.Gravity,
            .SubstepSeconds = substepSeconds,
            .InverseSubstepSquared = 1.f / (substepSeconds * substepSeconds),
            .MaxDepenetrationMotion = maxDepenetrationMotion,
            .RestitutionThreshold = VE::GravityLimits::FindRestitutionThreshold(settings.Gravity, substepSeconds),
            .Restitution = settings.Restitution,
            .Friction = settings.Friction,
            .MaxPairDepenetrationMotion = PairDepenetrationShare * maxDepenetrationMotion,
            .StepSeconds = deltaSeconds,
            .StepSlack = VE::GravityLimits::FindStepSlack(settings.Gravity, deltaSeconds)};
}
