#include "ColliderContactSolver.h"

#include "Core/ThreadUtils.h"
#include "Physics/Colliders/Solid.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace {

// Checks of a particle with a plane that a single task does: enough to make up for the cost of starting it. See "Several threads" in
// Docs/Physics.md.
constexpr std::size_t ChecksPerChunk{8192};

// How many checks with a plane last as one with a solid.
constexpr std::size_t SolidCheckCost{4};

// How many particles a single task takes. There is a collider.
std::size_t FindChunkSize(const std::size_t planeCount, const std::size_t solidCount) {
    return std::max(ChecksPerChunk / (planeCount + SolidCheckCost * solidCount), 1uz);
}

}

ColliderContactSolver::ColliderContactSolver(ThreadPool* const threadPool) : _threadPool{threadPool} {}

void ColliderContactSolver::Solve(const ContactSubstep& substep, const std::span<const uint32_t> particles, const MovingPlanes& planes, const MovingSolids& solids) {
    _chunkCount = 0;
    if (planes.Get().empty() && solids.Get().empty()) {
        return;
    }
    const auto chunkSize{FindChunkSize(planes.Get().size(), solids.Get().size())};
    _chunkCount = (particles.size() + chunkSize - 1) / chunkSize;
    if (_chunkContacts.size() < _chunkCount) {
        _chunkContacts.resize(_chunkCount);
    }
    VE::ThreadUtils::ForEachChunk(_threadPool, particles.size(), chunkSize, [&](const std::size_t begin, const std::size_t end) {
        // For each particle the planes come before the solids: nothing else has an order.
        auto& contacts{_chunkContacts[begin / chunkSize]};
        contacts.clear();
        _solvePlanes(substep, particles.subspan(begin, end - begin), planes, contacts);
        _solveSolids(substep, particles.subspan(begin, end - begin), solids, contacts);
    });
}

void ColliderContactSolver::SolveVelocities(const std::span<glm::vec3> velocities, const ContactBounce bounce) const {
    // A particle is in one chunk only.
    VE::ThreadUtils::ForEachChunk(_threadPool, _chunkCount, 1, [&](const std::size_t chunk, std::size_t) {
        for (const auto& [particle, normal, speedBefore, colliderSpeed] : _chunkContacts[chunk]) {
            // Seen from the surface of the collider, when it moves. The particle takes all the change.
            const auto speed{glm::dot(normal, velocities[particle]) - colliderSpeed};
            velocities[particle] += (bounce.FindSpeedAfter(speedBefore) - speed) * normal;
        }
    });
}

void ColliderContactSolver::_solvePlanes(const ContactSubstep& substep, const std::span<const uint32_t> particles, const MovingPlanes& planes,
                                         std::vector<Contact>& contacts) {
    const auto planesNow{planes.Get()};
    const auto speeds{planes.GetMotions()};
    for (const auto particle : particles) {
        // Nothing pushes a fixed particle.
        if (substep.Particles.InverseMasses[particle] == 0.f) {
            continue;
        }
        const auto& position{substep.Particles.Positions[particle]};
        for (auto plane{0uz}; plane < planesNow.size(); ++plane) {
            const auto& [normal, distance]{planesNow[plane]};
            if (const auto separation{glm::dot(normal, position) + distance - substep.Particles.Radii[particle]}; separation < 0.f) {
                // How fast its surface comes, where the particle is. Along itself, a plane does not move.
                const auto normalSpeed{glm::dot(speeds[plane].Gradient, position) + speeds[plane].Offset};
                _pushOut(substep, particle, {.Normal = normal, .Separation = separation, .NormalSpeed = normalSpeed}, contacts);
            }
        }
    }
}

void ColliderContactSolver::_solveSolids(const ContactSubstep& substep, const std::span<const uint32_t> particles, const MovingSolids& solids,
                                         std::vector<Contact>& contacts) {
    const auto solidsNow{solids.Get()};
    const auto motions{solids.GetMotions()};
    if (solidsNow.empty()) {
        return;
    }
    for (const auto particle : particles) {
        if (substep.Particles.InverseMasses[particle] == 0.f) {
            continue;
        }
        const auto& position{substep.Particles.Positions[particle]};
        const auto radius{substep.Particles.Radii[particle]};
        for (auto solid{0uz}; solid < solidsNow.size(); ++solid) {
            // A solid that moves and turns: how its surface goes where the particle is.
            const auto velocity{motions[solid].Velocity + glm::cross(motions[solid].AngularVelocity, position - solidsNow[solid].Position)};
            // Where the particle was when the substep began, as the solid saw it: what tells the sides of a mesh.
            const auto from{position - (substep.MotionOf(particle) - velocity * substep.Seconds)};
            const auto [normal, distance]{FindContact(solidsNow[solid], from, position, radius)};
            if (const auto separation{distance - radius}; separation < 0.f) {
                _pushOut(substep, particle, {.Normal = normal, .Separation = separation, .NormalSpeed = glm::dot(normal, velocity), .Velocity = velocity}, contacts);
            }
        }
    }
}

void ColliderContactSolver::_pushOut(const ContactSubstep& substep, const uint32_t particle, const Overlap& overlap, std::vector<Contact>& contacts) {
    const auto [normal, separation, normalSpeed, velocity]{overlap};
    contacts.push_back({.Particle = particle, .Normal = normal, .SpeedBefore = glm::dot(normal, substep.Particles.Velocities[particle]) - normalSpeed,
                        .ColliderSpeed = normalSpeed});
    const auto stopped{std::clamp((substep.LeavingTravel + normalSpeed * substep.Seconds - glm::dot(normal, substep.MotionOf(particle))) / -separation, 0.f, 1.f)};
    // Out of the old overlap all at once, but a self object no faster than SelfTravelShare (Macklin 2019 eq. 10).
    const auto selfDistance{substep.Particles.SelfDistances[particle]};
    const auto alreadyThere{-separation * (1.f - stopped)};
    const auto left{selfDistance > 0.f ? std::min(alreadyThere, VE::Particle::SelfTravelShare * selfDistance) : alreadyThere};
    substep.Particles.Positions[particle] += (-separation * stopped + left) * normal;
    substep.Particles.Corrections[particle] -= stopped * separation * normal;

    // What it slid along the surface in this substep is taken back.
    const auto slide{substep.MotionOf(particle) - velocity * substep.Seconds};
    substep.Move(particle, -substep.FindSlideTakenBack(slide - glm::dot(slide, normal) * normal, -separation));
}
