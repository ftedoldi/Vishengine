#include "ContactSolver.h"

#include "Physics/ParticleConstants.h"
#include "Physics/Solid.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace {

// Two spheres in the same place must still be taken apart, along any direction: a plane that is put over a pile leaves the spheres of
// each of its columns at the same point. Up, which is where a floor leaves room.
constexpr glm::vec3 SamePlaceDirection{0.f, 1.f, 0.f};

// The second particle of a contact with what does not give way, a plane or a solid: a particle that is never there.
constexpr uint32_t StaticSide{0xFFFFFFFF};

// Coulomb friction on a contact, applied to positions, as the friction of Macklin et al., "Unified Particle Physics for Real-Time
// Applications", 2014, with one coefficient for both static and kinetic friction. The same as SlideTakenBack of ParticleColliders.glsl.
// slide: how far the two sides moved along each other in this substep, only the part along the contact surface.
// hold: how much of that friction can undo: the friction coefficient times how deep the contact pushed, which stands for the normal force.
// Returns how much of slide to undo. Within hold, all of it: the sides stick (static friction). Beyond it, hold along the same
// direction: they keep sliding by the rest (kinetic friction).
// The comparison is exact: at length == hold both ways give slide. And it divides only when length > hold >= 0.
glm::vec3 SlideTakenBack(const glm::vec3 slide, const float hold) {
    const auto length{glm::length(slide)};
    return length > hold ? slide * (hold / length) : slide;
}

}

void ContactSolver::Solve(ParticleArrays& particles, const std::span<const ContactPair> pairs, const std::span<const uint32_t> collidingParticles,
                          const MovingPlanes& planes, const MovingSolids& solids, const ParticleSolverSettings& settings, const float substepSeconds) {
    auto& positions{particles.Positions};
    auto& corrections{particles.Corrections};
    const auto& velocities{particles.Velocities};
    const auto& inverseMasses{particles.InverseMasses};
    const auto& radii{particles.Radii};
    _touchingContacts.clear();
    // How far a particle went in this substep by its motion: its velocity, and what the constraints added to it. Not what took it out
    // of an overlap, which is not counted in the corrections.
    const auto motionOf{[&](const uint32_t particle) { return velocities[particle] * substepSeconds + corrections[particle]; }};
    // And what leaving an overlap may add to it.
    const auto allowance{VE::Particle::LeavingSubsteps * glm::length(settings.Gravity) * substepSeconds * substepSeconds};

    // Particle against particle: a distance constraint that only pushes, when they are closer than their radii. The velocities are still
    // the ones of the free motion: what they were doing before the contact.
    for (const auto [first, second, distance] : pairs) {
        const auto difference{positions[first] - positions[second]};
        const auto length{glm::length(difference)};
        const auto minimum{distance > 0.f ? distance : radii[first] + radii[second]};
        if (length >= minimum) {
            continue;
        }
        const auto normal{length < VE::Particle::SamePlaceDistance ? SamePlaceDirection : difference / length};
        _touchingContacts.push_back({.First = first, .Second = second, .Normal = normal,
                                     .NormalSpeedBefore = glm::dot(normal, velocities[first] - velocities[second])});
        const auto depth{minimum - length};
        const auto push{depth / (inverseMasses[first] + inverseMasses[second]) * normal};
        positions[first] += inverseMasses[first] * push;
        positions[second] -= inverseMasses[second] * push;
        // The part of the overlap that they made in this substep, by coming closer, is stopped: a motion. The rest was already there.
        const auto stopped{std::clamp((allowance - glm::dot(normal, motionOf(first) - motionOf(second))) / depth, 0.f, 1.f)};
        corrections[first] += stopped * inverseMasses[first] * push;
        corrections[second] -= stopped * inverseMasses[second] * push;

        // What the two slid along each other in this substep is taken back, shared as the push is: a motion too.
        const auto slide{motionOf(first) - motionOf(second)};
        const auto back{SlideTakenBack(slide - glm::dot(slide, normal) * normal, settings.Friction * depth) / (inverseMasses[first] + inverseMasses[second])};
        positions[first] -= inverseMasses[first] * back;
        positions[second] += inverseMasses[second] * back;
        corrections[first] -= inverseMasses[first] * back;
        corrections[second] += inverseMasses[second] * back;
    }

    // Particle against what does not give way, a plane or a solid: the particle takes all the correction.
    // separation: how far out of it the particle is, which is less than 0. surfaceSpeed: how fast its surface goes along normal where
    // the particle is. surfaceVelocity: how its surface moves along itself there.
    const auto pushOut{[&](const uint32_t particle, const glm::vec3 normal, const float separation, const float surfaceSpeed, const glm::vec3 surfaceVelocity) {
        _touchingContacts.push_back({.First = particle, .Second = StaticSide, .Normal = normal,
                                     .NormalSpeedBefore = glm::dot(normal, velocities[particle]) - surfaceSpeed, .StaticSpeed = surfaceSpeed});
        const auto stopped{std::clamp((allowance + surfaceSpeed * substepSeconds - glm::dot(normal, motionOf(particle))) / -separation, 0.f, 1.f)};
        // Out of the part of the overlap that was already there, all the way: but a particle of an object that is kept out of
        // itself by no more than it may travel in a substep (see SelfTravelShare). As the largest speed at which an overlap is
        // left in Macklin et al., "Small Steps in Physics Simulation", 2019, eq. 10.
        const auto selfDistance{particles.SelfDistances[particle]};
        const auto alreadyThere{-separation * (1.f - stopped)};
        const auto left{selfDistance > 0.f ? std::min(alreadyThere, VE::Particle::SelfTravelShare * selfDistance) : alreadyThere};
        positions[particle] += (-separation * stopped + left) * normal;
        corrections[particle] -= stopped * separation * normal;

        // What it slid along the surface in this substep is taken back.
        const auto slide{motionOf(particle) - surfaceVelocity * substepSeconds};
        const auto back{SlideTakenBack(slide - glm::dot(slide, normal) * normal, settings.Friction * -separation)};
        positions[particle] -= back;
        corrections[particle] -= back;
    }};
    const auto planesNow{planes.Get()};
    const auto planeSpeeds{planes.GetMotions()};
    const auto solidsNow{solids.Get()};
    const auto solidMotions{solids.GetMotions()};
    for (const auto particle : collidingParticles) {
        if (inverseMasses[particle] == 0.f) {
            continue;
        }
        for (auto plane{0uz}; plane < planesNow.size(); ++plane) {
            const auto& [normal, distance]{planesNow[plane]};
            const auto separation{glm::dot(normal, positions[particle]) + distance - radii[particle]};
            if (separation < 0.f) {
                // A plane that moves: how fast its surface comes, where the particle is. Along itself, a plane does not move.
                pushOut(particle, normal, separation, glm::dot(planeSpeeds[plane].Gradient, positions[particle]) + planeSpeeds[plane].Offset, glm::vec3{0.f});
            }
        }
        for (auto solid{0uz}; solid < solidsNow.size(); ++solid) {
            // A solid that moves and turns: how its surface goes where the particle is.
            const auto surfaceVelocity{solidMotions[solid].Velocity + glm::cross(solidMotions[solid].AngularVelocity, positions[particle] - solidsNow[solid].Position)};
            // How the particle moved in this substep, as the solid saw it: what tells the sides of a mesh.
            const auto [normal, distance]{FindSurface(solidsNow[solid], positions[particle], motionOf(particle) - surfaceVelocity * substepSeconds, radii[particle])};
            if (const auto separation{distance - radii[particle]}; separation < 0.f) {
                pushOut(particle, normal, separation, glm::dot(normal, surfaceVelocity), surfaceVelocity);
            }
        }
    }
}

void ContactSolver::SolveVelocities(ParticleArrays& particles, const ParticleSolverSettings& settings, const float substepSeconds) {
    auto& velocities{particles.Velocities};
    const auto& inverseMasses{particles.InverseMasses};
    // Slower impacts do not bounce: what the gravity adds in a couple of substeps. Otherwise a particle at rest on the floor, which the
    // gravity pushes into it at every substep, would bounce up by a little every time.
    const auto restingSpeed{VE::Particle::RestingSubsteps * glm::length(settings.Gravity) * substepSeconds};
    for (const auto& [first, second, normal, normalSpeedBefore, staticSpeed] : _touchingContacts) {
        const auto isStatic{second == StaticSide};
        const auto weightFirst{inverseMasses[first]};
        const auto weightSecond{isStatic ? 0.f : inverseMasses[second]};
        // Of the first seen from the second: from the surface of the plane, when it moves.
        const auto normalSpeed{glm::dot(normal, velocities[first] - (isStatic ? glm::vec3{0.f} : velocities[second])) - staticSpeed};
        // Coming closer: they bounce back by the restitution. Already going apart: they go on as they were, the push does not add to it.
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
