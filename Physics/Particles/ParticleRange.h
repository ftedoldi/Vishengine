#pragma once

#include <cstdint>

/**
 * \brief Where the particles of an object are in a solver: one after the other, in places that stay the same as long
 *  as they exist.
 */
struct ParticleRange {
    uint32_t First{0};

    uint32_t Count{0};
};

/**
 * \brief Where the constraints of an object are in a solver: one after the other, in places that stay the same as long
 *  as they exist.
 */
struct ConstraintRange {
    uint32_t First{0};

    uint32_t Count{0};
};
