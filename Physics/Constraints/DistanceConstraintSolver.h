#pragma once

#include "Physics/Constraints/ColoredConstraints.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/SubstepParticles.h"
#include "Threading/ThreadPool.h"

#include <span>

/**
 * \brief The distance constraints of a solver on the CPU, which pull their particles back in each substep. See
 *  Docs/Physics.md.
 */
class DistanceConstraintSolver {
public:
    /**
     * \brief Makes the solver without constraints.
     * \param threadPool The threads that share the constraints, null to do everything in the calling thread. The motion
     *  is the same in both cases. It outlives the solver.
     */
    explicit DistanceConstraintSolver(ThreadPool* threadPool = nullptr);

    /**
     * \brief Adds constraints, which keep particles at a distance.
     * \param constraints The constraints. Their particles exist.
     * \param inverseMasses 1 / the mass of all the particles of the solver, in 1/kg, 0 for the fixed ones.
     * \return The places of the constraints, in the same order.
     */
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    /**
     * \brief Removes constraints. Their places are used again for the next ones.
     * \param constraints The places that Add() gave to the constraints.
     */
    void Remove(ConstraintRange constraints);

    /**
     * \brief Makes constraints of any color possible at some particles again, when the particles are added or removed.
     * \param particles The particles. No constraint is on them.
     */
    void FreeParticleColors(ParticleRange particles);

    /**
     * \brief Moves the particles of each constraint towards the distance it keeps, once.
     * \param particles The particles of the solver.
     * \param substepSeconds The time that passes in the substep, in seconds, more than 0.
     */
    void Solve(SubstepParticles particles, float substepSeconds);

    /**
     * \brief Tells which constraints there are, and their colors.
     * \return The constraints.
     */
    [[nodiscard]] const ColoredConstraints& GetConstraints() const;

private:
    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    ColoredConstraints _constraints{};
};
