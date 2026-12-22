#include "ContactSolver.h"

#include "Physics/Colliders/Solid.h"
#include "Physics/Particles/GravityLimits.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace {

// Two particles in the same place are taken apart up, where a floor leaves room.
constexpr glm::vec3 SamePlaceDirection{0.f, 1.f, 0.f};

// The second particle of a contact with a plane or a solid.
constexpr uint32_t StaticSide{0xFFFFFFFF};

// Coulomb friction in positions (Macklin 2014), as SlideTakenBack of ParticleColliders.glsl. slide: along the surface in this
// substep. hold: friction times depth. Returns how much of slide to undo: all of it within hold, else hold along it.
glm::vec3 SlideTakenBack(const glm::vec3 slide, const float hold) {
    const auto length{glm::length(slide)};
    return length > hold ? slide * (hold / length) : slide;
}

}

void ContactSolver::Solve(const ContactParticles particles, const FoundContacts found, const MovingPlanes& planes, const MovingSolids& solids,
                          const ParticleSolverSettings& settings, const float substepSeconds) {
    _touchingContacts.clear();
    const Substep substep{.Particles = particles,
                          .Seconds = substepSeconds,
                          .Friction = settings.Friction,
                          .LeavingTravel = VE::GravityLimits::FindLeavingTravel(settings.Gravity, substepSeconds)};
    _solvePairs(substep, found.Pairs);
    for (const auto particle : found.CollidingParticles) {
        // Nothing pushes a fixed particle.
        if (particles.InverseMasses[particle] != 0.f) {
            _solvePlanes(substep, particle, planes);
            _solveSolids(substep, particle, solids);
        }
    }
}

void ContactSolver::SolveVelocities(const std::span<glm::vec3> velocities, const std::span<const float> inverseMasses, const ParticleSolverSettings& settings,
                                    const float substepSeconds) {
    // Slower impacts do not bounce, so that what rests on the floor stays.
    const auto restingSpeed{VE::GravityLimits::FindRestingSpeed(settings.Gravity, substepSeconds)};
    for (const auto& [first, second, normal, normalSpeedBefore, staticSpeed] : _touchingContacts) {
        const auto isStatic{second == StaticSide};
        const auto weightFirst{inverseMasses[first]};
        const auto weightSecond{isStatic ? 0.f : inverseMasses[second]};
        // Of the first seen from the second: from the surface of the plane, when it moves.
        const auto normalSpeed{glm::dot(normal, velocities[first] - (isStatic ? glm::vec3{0.f} : velocities[second])) - staticSpeed};
        // Coming closer: bounce by the restitution. Going apart: unchanged.
        const auto isImpact{normalSpeedBefore < -restingSpeed};
        const auto wantedSpeed{isImpact ? -settings.Restitution * normalSpeedBefore : std::max(normalSpeedBefore, 0.f)};
        // Shared as the corrections are, by the inverse masses: the momentum does not change.
        const auto change{(wantedSpeed - normalSpeed) / (weightFirst + weightSecond) * normal};
        velocities[first] += weightFirst * change;
        if (!isStatic) {
            velocities[second] -= weightSecond * change;
        }
    }
}

glm::vec3 ContactSolver::Substep::MotionOf(const uint32_t particle) const {
    return Particles.Velocities[particle] * Seconds + Particles.Corrections[particle];
}

void ContactSolver::Substep::Move(const uint32_t particle, const glm::vec3 offset) const {
    Particles.Positions[particle] += offset;
    Particles.Corrections[particle] += offset;
}

void ContactSolver::_solvePairs(const Substep& substep, const std::span<const ContactPair> pairs) {
    const auto positions{substep.Particles.Positions};
    const auto radii{substep.Particles.Radii};
    for (const auto& pair : pairs) {
        const auto difference{positions[pair.First] - positions[pair.Second]};
        const auto length{glm::length(difference)};
        const auto minimum{pair.Distance > 0.f ? pair.Distance : radii[pair.First] + radii[pair.Second]};
        if (length < minimum) {
            _pushApart(substep, pair, length < VE::Particle::SamePlaceDistance ? SamePlaceDirection : difference / length, minimum - length);
        }
    }
}

void ContactSolver::_pushApart(const Substep& substep, const ContactPair& pair, const glm::vec3 normal, const float depth) {
    const auto& [positions, corrections, velocities, inverseMasses, radii, selfDistances]{substep.Particles};
    const auto first{pair.First};
    const auto second{pair.Second};
    _touchingContacts.push_back({.First = first, .Second = second, .Normal = normal,
                                 .NormalSpeedBefore = glm::dot(normal, velocities[first] - velocities[second])});

    const auto weightSum{inverseMasses[first] + inverseMasses[second]};
    const auto push{depth / weightSum * normal};
    positions[first] += inverseMasses[first] * push;
    positions[second] -= inverseMasses[second] * push;
    // The overlap made in this substep is stopped. The rest was already there.
    const auto stopped{std::clamp((substep.LeavingTravel - glm::dot(normal, substep.MotionOf(first) - substep.MotionOf(second))) / depth, 0.f, 1.f)};
    corrections[first] += stopped * inverseMasses[first] * push;
    corrections[second] -= stopped * inverseMasses[second] * push;

    // Friction, shared as the push is.
    const auto slide{substep.MotionOf(first) - substep.MotionOf(second)};
    const auto back{SlideTakenBack(slide - glm::dot(slide, normal) * normal, substep.Friction * depth) / weightSum};
    substep.Move(first, -inverseMasses[first] * back);
    substep.Move(second, inverseMasses[second] * back);
}

void ContactSolver::_solvePlanes(const Substep& substep, const uint32_t particle, const MovingPlanes& planes) {
    const auto planesNow{planes.Get()};
    const auto speeds{planes.GetMotions()};
    const auto& position{substep.Particles.Positions[particle]};
    for (auto plane{0uz}; plane < planesNow.size(); ++plane) {
        const auto& [normal, distance]{planesNow[plane]};
        if (const auto separation{glm::dot(normal, position) + distance - substep.Particles.Radii[particle]}; separation < 0.f) {
            // How fast its surface comes, where the particle is. Along itself, a plane does not move.
            _pushOut(substep, particle, {.Normal = normal, .Separation = separation, .NormalSpeed = glm::dot(speeds[plane].Gradient, position) + speeds[plane].Offset});
        }
    }
}

void ContactSolver::_solveSolids(const Substep& substep, const uint32_t particle, const MovingSolids& solids) {
    const auto solidsNow{solids.Get()};
    const auto motions{solids.GetMotions()};
    const auto& position{substep.Particles.Positions[particle]};
    const auto radius{substep.Particles.Radii[particle]};
    for (auto solid{0uz}; solid < solidsNow.size(); ++solid) {
        // A solid that moves and turns: how its surface goes where the particle is.
        const auto velocity{motions[solid].Velocity + glm::cross(motions[solid].AngularVelocity, position - solidsNow[solid].Position)};
        // Where the particle was when the substep began, as the solid saw it: what tells the sides of a mesh.
        const auto from{position - (substep.MotionOf(particle) - velocity * substep.Seconds)};
        const auto [normal, distance]{FindContact(solidsNow[solid], from, position, radius)};
        if (const auto separation{distance - radius}; separation < 0.f) {
            _pushOut(substep, particle, {.Normal = normal, .Separation = separation, .NormalSpeed = glm::dot(normal, velocity), .Velocity = velocity});
        }
    }
}

void ContactSolver::_pushOut(const Substep& substep, const uint32_t particle, const Overlap& overlap) {
    const auto [normal, separation, normalSpeed, velocity]{overlap};
    _touchingContacts.push_back({.First = particle, .Second = StaticSide, .Normal = normal,
                                 .NormalSpeedBefore = glm::dot(normal, substep.Particles.Velocities[particle]) - normalSpeed, .StaticSpeed = normalSpeed});
    const auto stopped{std::clamp((substep.LeavingTravel + normalSpeed * substep.Seconds - glm::dot(normal, substep.MotionOf(particle))) / -separation, 0.f, 1.f)};
    // Out of the old overlap all at once, but a self object no faster than SelfTravelShare (Macklin 2019 eq. 10).
    const auto selfDistance{substep.Particles.SelfDistances[particle]};
    const auto alreadyThere{-separation * (1.f - stopped)};
    const auto left{selfDistance > 0.f ? std::min(alreadyThere, VE::Particle::SelfTravelShare * selfDistance) : alreadyThere};
    substep.Particles.Positions[particle] += (-separation * stopped + left) * normal;
    substep.Particles.Corrections[particle] -= stopped * separation * normal;

    // What it slid along the surface in this substep is taken back.
    const auto slide{substep.MotionOf(particle) - velocity * substep.Seconds};
    substep.Move(particle, -SlideTakenBack(slide - glm::dot(slide, normal) * normal, substep.Friction * -separation));
}
