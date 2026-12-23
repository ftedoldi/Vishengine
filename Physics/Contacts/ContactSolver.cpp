#include "ContactSolver.h"

#include "Physics/Particles/GravityLimits.h"

ContactSolver::ContactSolver(ThreadPool* const threadPool) : _colliders{threadPool} {}

void ContactSolver::Solve(const ContactParticles particles, const FoundContacts found, const MovingPlanes& planes, const MovingSolids& solids,
                          const ParticleSolverSettings& settings, const float substepSeconds) {
    const ContactSubstep substep{.Particles = particles,
                                 .Seconds = substepSeconds,
                                 .Friction = settings.Friction,
                                 .LeavingTravel = VE::GravityLimits::FindLeavingTravel(settings.Gravity, substepSeconds)};
    _pairs.Solve(substep, found.Pairs);
    _colliders.Solve(substep, found.CollidingParticles, planes, solids);
}

void ContactSolver::SolveVelocities(const std::span<glm::vec3> velocities, const std::span<const float> inverseMasses, const ParticleSolverSettings& settings,
                                    const float substepSeconds) {
    const ContactBounce bounce{.Restitution = settings.Restitution, .RestingSpeed = VE::GravityLimits::FindRestingSpeed(settings.Gravity, substepSeconds)};
    _pairs.SolveVelocities(velocities, inverseMasses, bounce);
    _colliders.SolveVelocities(velocities, bounce);
}
