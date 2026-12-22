#include "SolverUtils.h"

ParticleSolverSettings VE::SolverUtils::MakeSettings(const PhysicsSettings& settings, const uint32_t substeps) {
    return {.Gravity = settings.Gravity, .Substeps = substeps, .Restitution = settings.Restitution, .Friction = settings.Friction};
}
