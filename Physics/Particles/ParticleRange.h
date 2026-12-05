#pragma once

#include <cstdint>

// Where the particles of an object are in the arrays of the ParticleSolver: always contiguous, and never moved while they exist.
struct ParticleRange {
    uint32_t First{0};

    uint32_t Count{0};
};

// Where the constraints of an object are in the ParticleSolver, the same way.
struct ConstraintRange {
    uint32_t First{0};

    uint32_t Count{0};
};
