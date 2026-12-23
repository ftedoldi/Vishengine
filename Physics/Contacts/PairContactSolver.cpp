#include "PairContactSolver.h"

#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace {

// Two particles in the same place are taken apart up, where a floor leaves room.
constexpr glm::vec3 SamePlaceDirection{0.f, 1.f, 0.f};

}

void PairContactSolver::Solve(const ContactSubstep& substep, const std::span<const ContactPair> pairs) {
    _contacts.clear();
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

void PairContactSolver::SolveVelocities(const std::span<glm::vec3> velocities, const std::span<const float> inverseMasses, const ContactBounce bounce) const {
    for (const auto& [first, second, normal, speedBefore] : _contacts) {
        const auto speed{glm::dot(normal, velocities[first] - velocities[second])};
        // Shared as the corrections are, by the inverse masses: the momentum does not change.
        const auto change{(bounce.FindSpeedAfter(speedBefore) - speed) / (inverseMasses[first] + inverseMasses[second]) * normal};
        velocities[first] += inverseMasses[first] * change;
        velocities[second] -= inverseMasses[second] * change;
    }
}

void PairContactSolver::_pushApart(const ContactSubstep& substep, const ContactPair& pair, const glm::vec3 normal, const float depth) {
    const auto& [positions, corrections, velocities, inverseMasses, radii, selfDistances]{substep.Particles};
    const auto first{pair.First};
    const auto second{pair.Second};
    _contacts.push_back({.First = first, .Second = second, .Normal = normal, .SpeedBefore = glm::dot(normal, velocities[first] - velocities[second])});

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
    const auto back{substep.FindSlideTakenBack(slide - glm::dot(slide, normal) * normal, depth) / weightSum};
    substep.Move(first, -inverseMasses[first] * back);
    substep.Move(second, inverseMasses[second] * back);
}
