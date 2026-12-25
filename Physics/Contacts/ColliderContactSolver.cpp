#include "ColliderContactSolver.h"

#include "Physics/Colliders/ColliderChecks.h"
#include "Physics/Colliders/Solid.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"
#include "Threading/ThreadUtils.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace {

// How a particle is in a plane or in a solid.
struct Overlap {
    // Out of the collider.
    glm::vec3 Normal{};

    // Between the two surfaces: less than 0.
    float Separation{};

    // Of the surface of the collider, where the particle is: along the normal, and in all.
    float NormalSpeed{};

    glm::vec3 Velocity{0.f};
};

// The particle takes all the correction. What touched is added to contacts, as in the next two.
void PushOut(const ContactSubstep& substep, const uint32_t particle, const Overlap& overlap, std::vector<ColliderContact>& contacts) {
    const auto [normal, separation, normalSpeed, velocity]{overlap};
    contacts.push_back({.Particle = particle, .Normal = normal, .SpeedBefore = glm::dot(normal, substep.Particles.Velocities[particle]) - normalSpeed,
                        .ColliderSpeed = normalSpeed});
    const auto stopped{std::clamp((substep.MaxDepenetrationMotion + normalSpeed * substep.Seconds - glm::dot(normal, substep.MotionOf(particle))) / -separation, 0.f, 1.f)};
    // Out of the old overlap all at once, but a self object no faster than SelfTravelShare (Macklin 2019 eq. 10).
    const auto selfDistance{substep.Particles.SelfDistances[particle]};
    const auto alreadyThere{-separation * (1.f - stopped)};
    const auto left{selfDistance > 0.f ? std::min(alreadyThere, VE::Particle::SelfTravelShare * selfDistance) : alreadyThere};
    substep.Particles.Positions[particle] += (-separation * stopped + left) * normal;
    substep.Particles.Corrections[particle] -= stopped * separation * normal;

    // What it slid along the surface in this substep is taken back.
    const auto slide{substep.MotionOf(particle) - velocity * substep.Seconds};
    substep.Particles.Move(particle, -substep.FindSlideTakenBack(slide - glm::dot(slide, normal) * normal, -separation));
}

void SolvePlanes(const ContactSubstep& substep, const std::span<const uint32_t> particles, const MovingPlanes& planes, std::vector<ColliderContact>& contacts) {
    const auto planesNow{planes.Get()};
    const auto velocities{planes.GetVelocities()};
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
                const auto normalSpeed{glm::dot(velocities[plane].Gradient, position) + velocities[plane].Offset};
                PushOut(substep, particle, {.Normal = normal, .Separation = separation, .NormalSpeed = normalSpeed}, contacts);
            }
        }
    }
}

void SolveSolids(const ContactSubstep& substep, const std::span<const uint32_t> particles, const MovingSolids& solids, std::vector<ColliderContact>& contacts) {
    const auto solidsNow{solids.Get()};
    const auto velocities{solids.GetVelocities()};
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
            const auto velocity{velocities[solid].Linear + glm::cross(velocities[solid].Angular, position - solidsNow[solid].Position)};
            // Where the particle was when the substep began, as the solid saw it: what tells the sides of a mesh.
            const auto from{position - (substep.MotionOf(particle) - velocity * substep.Seconds)};
            const auto [normal, distance]{FindContact(solidsNow[solid], from, position, radius)};
            if (const auto separation{distance - radius}; separation < 0.f) {
                PushOut(substep, particle, {.Normal = normal, .Separation = separation, .NormalSpeed = glm::dot(normal, velocity), .Velocity = velocity}, contacts);
            }
        }
    }
}

}

ColliderContactSolver::ColliderContactSolver(ThreadPool* const threadPool) : _threadPool{threadPool} {}

void ColliderContactSolver::Solve(const ContactSubstep& substep, const std::span<const uint32_t> particles, const MovingPlanes& planes,
                                  const MovingSolids& solids) {
    _chunkCount = 0;
    if (planes.Get().empty() && solids.Get().empty()) {
        return;
    }
    const auto chunkSize{VE::ColliderChecks::FindChunkSize(planes.Get().size(), solids.Get().size())};
    const auto solveChunk{[&](const std::size_t begin, const std::size_t end, std::vector<ColliderContact>& contacts) {
        // For each particle the planes come before the solids: nothing else has an order.
        contacts.clear();
        SolvePlanes(substep, particles.subspan(begin, end - begin), planes, contacts);
        SolveSolids(substep, particles.subspan(begin, end - begin), solids, contacts);
    }};
    _chunkCount = VE::ThreadUtils::CollectFromChunks(_threadPool, particles.size(), chunkSize, _contacts, solveChunk).size();
}

void ColliderContactSolver::SolveVelocities(const std::span<glm::vec3> velocities, const ContactBounce bounce) const {
    // A particle is in one chunk only.
    VE::ThreadUtils::ForEachChunk(_threadPool, _chunkCount, 1, [&](const std::size_t chunk, std::size_t) {
        for (const auto& [particle, normal, speedBefore, colliderSpeed] : _contacts[chunk]) {
            // Seen from the surface of the collider, when it moves. The particle takes all the change.
            const auto speed{glm::dot(normal, velocities[particle]) - colliderSpeed};
            velocities[particle] += (bounce.FindSpeedAfter(speedBefore) - speed) * normal;
        }
    });
}
