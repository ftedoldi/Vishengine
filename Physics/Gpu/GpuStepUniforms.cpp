#include "GpuStepUniforms.h"

#include "Physics/Particles/GravityLimits.h"

namespace {

// Of VE::Particle::LeavingSubsteps, for the overlaps between particles. See Docs/Physics.md.
constexpr float LeavingShare{0.25f};

}

GpuStepUniforms MakeStepUniforms(const ParticleSolverSettings& settings, const float deltaSeconds) {
    const float substepSeconds{deltaSeconds / static_cast<float>(settings.Substeps)};
    const float allowance{VE::GravityLimits::FindLeavingTravel(settings.Gravity, substepSeconds)};
    return {.Gravity = settings.Gravity,
            .SubstepSeconds = substepSeconds,
            .InverseSubstepSquared = 1.f / (substepSeconds * substepSeconds),
            .Allowance = allowance,
            .RestingSpeed = VE::GravityLimits::FindRestingSpeed(settings.Gravity, substepSeconds),
            .Restitution = settings.Restitution,
            .Friction = settings.Friction,
            .LeavingLimit = LeavingShare * allowance,
            .StepSeconds = deltaSeconds,
            .StepSlack = VE::GravityLimits::FindStepSlack(settings.Gravity, deltaSeconds)};
}
