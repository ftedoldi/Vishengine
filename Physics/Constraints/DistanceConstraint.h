#pragma once

#include <cstdint>

/**
 * \brief Keeps two particles, given by their indices, at a distance: a rod, a spring, a segment of a rope, a thread of
 *  a cloth.
 */
struct DistanceConstraint {
    uint32_t First{};

    uint32_t Second{};

    /**
     * \brief The distance that the particles are kept at, in meters.
     */
    float RestLength{};

    /**
     * \brief The inverse of the stiffness, in meters per newton: 0 is a rigid rod. It means the same whatever the step
     *  and the substeps are.
     */
    float Compliance{0.f};
};
