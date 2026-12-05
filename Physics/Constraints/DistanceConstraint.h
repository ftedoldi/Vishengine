#pragma once

#include <cstdint>

// Keeps two particles at a distance: a rod, a spring, a segment of a rope or a thread of a cloth.
struct DistanceConstraint {
    uint32_t First{};

    uint32_t Second{};

    float RestLength{};

    // The inverse of the stiffness, in meters per newton: 0 is a rigid rod. Independent of the step and the substeps.
    float Compliance{0.f};
};
