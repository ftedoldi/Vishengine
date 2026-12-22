#include "GpuStepUniforms.h"

#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

namespace {

// Of VE::Particle::LeavingSubsteps, for the overlaps between particles. See Docs/Physics.md.
constexpr float LeavingShare{0.25f};

}

GpuStepUniforms MakeStepUniforms(const ParticleSolverSettings& settings, const float deltaSeconds) {
    const float substepSeconds{deltaSeconds / static_cast<float>(settings.Substeps)};
    const float gravity{glm::length(settings.Gravity)};
    const float allowance{VE::Particle::LeavingSubsteps * gravity * substepSeconds * substepSeconds};
    return {.Gravity = settings.Gravity,
            .SubstepSeconds = substepSeconds,
            .InverseSubstepSquared = 1.f / (substepSeconds * substepSeconds),
            .Allowance = allowance,
            .RestingSpeed = VE::Particle::RestingSubsteps * gravity * substepSeconds,
            .Restitution = settings.Restitution,
            .Friction = settings.Friction,
            .LeavingLimit = LeavingShare * allowance,
            .StepSeconds = deltaSeconds,
            .StepSlack = gravity * deltaSeconds * deltaSeconds};
}
