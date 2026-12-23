#include "DistanceConstraintSolver.h"

#include "Physics/Constraints/ConstraintConstants.h"
#include "Shaders/GlslShaders/Particles/ParticleConstants.h"
#include "Threading/ThreadUtils.h"

#include <glm/geometric.hpp>

#include <cstddef>
#include <cstdint>

namespace {

// Constraints that a single task solves: enough to make up for the cost of starting it. See "Several threads" in Docs/Physics.md.
constexpr std::size_t ConstraintChunkSize{256};

void SolveInOrder(const SubstepParticles particles, const std::span<const DistanceConstraint> constraints, const float substepSeconds) {
    const auto substepSquared{substepSeconds * substepSeconds};
    for (const auto& [first, second, restLength, compliance] : constraints) {
        const auto firstWeight{particles.InverseMasses[first]};
        const auto secondWeight{particles.InverseMasses[second]};
        const auto difference{particles.Positions[first] - particles.Positions[second]};
        const auto length{glm::length(difference)};
        if (length < VE::Particle::SamePlaceDistance) {
            continue;
        }
        const auto error{length - restLength};
        const auto direction{difference / length};
        // XPBD delta lambda, one correction per substep: lambda starts from 0. The weights are not both 0: two fixed particles have no color.
        const auto deltaLambda{-error / (firstWeight + secondWeight + compliance / substepSquared)};
        particles.Move(first, firstWeight * deltaLambda * direction);
        particles.Move(second, -secondWeight * deltaLambda * direction);
    }
}

}

DistanceConstraintSolver::DistanceConstraintSolver(ThreadPool* const threadPool) : _threadPool{threadPool} {}

ConstraintRange DistanceConstraintSolver::Add(const std::span<const DistanceConstraint> constraints, const std::span<const float> inverseMasses) {
    return _constraints.Add(constraints, inverseMasses);
}

void DistanceConstraintSolver::Remove(const ConstraintRange constraints) {
    _constraints.Remove(constraints);
}

void DistanceConstraintSolver::FreeParticleColors(const ParticleRange particles) {
    _constraints.FreeParticleColors(particles);
}

void DistanceConstraintSolver::Solve(const SubstepParticles particles, const float substepSeconds) {
    // Gauss-Seidel, color after color: two constraints of a color move no particle in common, so threads can share them.
    const auto sorted{_constraints.SortByColor()};
    for (uint32_t color{0}; color < VE::Constraint::SerialColor; ++color) {
        const auto constraints{sorted.GetColor(color)};
        VE::ThreadUtils::ForEachChunk(_threadPool, constraints.size(), ConstraintChunkSize, [&](const std::size_t begin, const std::size_t end) {
            SolveInOrder(particles, constraints.subspan(begin, end - begin), substepSeconds);
        });
    }
    SolveInOrder(particles, sorted.GetColor(VE::Constraint::SerialColor), substepSeconds);
}

const ColoredConstraints& DistanceConstraintSolver::GetConstraints() const {
    return _constraints;
}
