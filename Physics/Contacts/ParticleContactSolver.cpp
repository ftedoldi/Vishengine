#include "ParticleContactSolver.h"

#include "Shaders/GlslShaders/Particles/ParticleConstants.h"
#include "Threading/ThreadUtils.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cstddef>

namespace {

// Pairs that a single task solves: enough to make up for the cost of starting it. See "Several threads" in Docs/Physics.md.
constexpr std::size_t PairChunkSize{256};

// Chunks of them, for the velocities, which take less.
constexpr std::size_t VelocityChunkSize{2};

// Two particles in the same place are taken apart up, where a floor leaves room.
constexpr glm::vec3 SamePlaceDirection{0.f, 1.f, 0.f};

// A distance constraint that only pushes, with friction. The normal goes from the second to the first.
void PushApart(const ContactSubstep& substep, const CandidatePair& pair, const glm::vec3 normal, const float depth, std::vector<ParticleContact>& contacts) {
    const auto velocities{substep.Particles.Velocities};
    const auto first{pair.First};
    const auto second{pair.Second};
    contacts.push_back({.First = first, .Second = second, .Normal = normal, .SpeedBefore = glm::dot(normal, velocities[first] - velocities[second])});

    const auto firstWeight{substep.Particles.InverseMasses[first]};
    const auto secondWeight{substep.Particles.InverseMasses[second]};
    const auto push{depth / (firstWeight + secondWeight) * normal};
    // The overlap made in this substep is stopped. The rest was already there.
    const auto stopped{std::clamp((substep.MaxDepenetrationMotion - glm::dot(normal, substep.MotionOf(first) - substep.MotionOf(second))) / depth, 0.f, 1.f)};
    substep.Particles.Move(first, firstWeight * push, stopped);
    substep.Particles.Move(second, -secondWeight * push, stopped);

    // Friction, shared as the push is.
    const auto slide{substep.MotionOf(first) - substep.MotionOf(second)};
    const auto back{substep.FindSlideTakenBack(slide - glm::dot(slide, normal) * normal, depth) / (firstWeight + secondWeight)};
    substep.Particles.Move(first, -firstWeight * back);
    substep.Particles.Move(second, secondWeight * back);
}

void SolvePairs(const ContactSubstep& substep, const std::span<const CandidatePair> pairs, std::vector<ParticleContact>& contacts) {
    const auto positions{substep.Particles.Positions};
    const auto radii{substep.Particles.Radii};
    for (const auto& pair : pairs) {
        const auto difference{positions[pair.First] - positions[pair.Second]};
        const auto length{glm::length(difference)};
        const auto minimum{pair.Distance > 0.f ? pair.Distance : radii[pair.First] + radii[pair.Second]};
        if (length < minimum) {
            PushApart(substep, pair, length < VE::Particle::SamePlaceDistance ? SamePlaceDirection : difference / length, minimum - length, contacts);
        }
    }
}

void Bounce(const std::span<const ParticleContact> contacts, const std::span<glm::vec3> velocities, const std::span<const float> inverseMasses,
            const ContactBounce bounce) {
    for (const auto& [first, second, normal, speedBefore] : contacts) {
        const auto speed{glm::dot(normal, velocities[first] - velocities[second])};
        // Shared as the corrections are, by the inverse masses: the momentum does not change.
        const auto change{(bounce.FindSpeedAfter(speedBefore) - speed) / (inverseMasses[first] + inverseMasses[second]) * normal};
        // A fixed particle is not written, as in SubstepParticles::Move().
        if (inverseMasses[first] > 0.f) {
            velocities[first] += inverseMasses[first] * change;
        }
        if (inverseMasses[second] > 0.f) {
            velocities[second] -= inverseMasses[second] * change;
        }
    }
}

}

ParticleContactSolver::ParticleContactSolver(ThreadPool* const threadPool) : _threadPool{threadPool} {}

void ParticleContactSolver::SetPairs(const std::span<const CandidatePair> pairs, const std::span<const float> inverseMasses) {
    _pairs.Set(pairs, inverseMasses);
}

void ParticleContactSolver::Solve(const ContactSubstep& substep) {
    // Gauss-Seidel, color after color, as the distance constraints. The serial color is one chunk.
    for (uint32_t color{0}; color < _pairs.GetColorCount(); ++color) {
        const auto pairs{_pairs.GetColor(color)};
        const auto chunkSize{color == VE::Constraint::SerialColor ? pairs.size() : PairChunkSize};
        const auto solveChunk{[&](const std::size_t begin, const std::size_t end, std::vector<ParticleContact>& contacts) {
            contacts.clear();
            SolvePairs(substep, pairs.subspan(begin, end - begin), contacts);
        }};
        auto& [chunks, chunkCount]{_contacts[color]};
        chunkCount = VE::ThreadUtils::CollectFromChunks(_threadPool, pairs.size(), chunkSize, chunks, solveChunk).size();
    }
}

void ParticleContactSolver::SolveVelocities(const std::span<glm::vec3> velocities, const std::span<const float> inverseMasses, const ContactBounce bounce) const {
    for (uint32_t color{0}; color < _pairs.GetColorCount(); ++color) {
        const auto chunks{std::span{_contacts[color].Chunks}.first(_contacts[color].ChunkCount)};
        VE::ThreadUtils::ForEachChunk(_threadPool, chunks.size(), VelocityChunkSize, [&](const std::size_t begin, const std::size_t end) {
            for (const auto& contacts : chunks.subspan(begin, end - begin)) {
                Bounce(contacts, velocities, inverseMasses, bounce);
            }
        });
    }
}
