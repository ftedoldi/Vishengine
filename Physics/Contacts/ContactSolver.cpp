#include "ContactSolver.h"

#include "Physics/Contacts/ContactSubstep.h"
#include "Physics/Particles/GravityLimits.h"

ContactSolver::ContactSolver(ThreadPool* const threadPool) : _pairs{threadPool}, _colliders{threadPool} {}

void ContactSolver::BeginStep(const CandidateContacts& found, const std::span<const float> inverseMasses) {
    _pairs.SetPairs(found.Pairs, inverseMasses);
    _collidingParticles = found.CollidingParticles;
}

void ContactSolver::Solve(const SubstepParticles particles, const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings,
                          const float substepSeconds) {
    const ContactSubstep substep{.Particles = particles,
                                 .Seconds = substepSeconds,
                                 .Friction = settings.Friction,
                                 .MaxDepenetrationMotion = VE::GravityLimits::FindMaxDepenetrationMotion(settings.Gravity, substepSeconds)};
    _pairs.Solve(substep);
    _colliders.Solve(substep, _collidingParticles, planes, solids);
}

void ContactSolver::SolveVelocities(const std::span<glm::vec3> velocities, const std::span<const float> inverseMasses, const ParticleSolverSettings& settings,
                                    const float substepSeconds) const {
    const ContactBounce bounce{.Restitution = settings.Restitution, .RestitutionThreshold = VE::GravityLimits::FindRestitutionThreshold(settings.Gravity, substepSeconds)};
    _pairs.SolveVelocities(velocities, inverseMasses, bounce);
    _colliders.SolveVelocities(velocities, bounce);
}
