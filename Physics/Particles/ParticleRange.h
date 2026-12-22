#pragma once

#include <cstdint>

/**
 * \brief Where the particles of an object are in a solver: one after the other, in places that stay the same as long
 *  as they exist.
 */
struct ParticleRange {
    uint32_t First{0};

    uint32_t Count{0};

    /**
     * \brief Tells whether a particle is one of the object.
     * \param particle The index of the particle.
     * \return Whether its place is one of these.
     */
    [[nodiscard]] constexpr bool Contains(uint32_t particle) const;
};

/**
 * \brief Where the constraints of an object are in a solver: one after the other, in places that stay the same as long
 *  as they exist.
 */
struct ConstraintRange {
    uint32_t First{0};

    uint32_t Count{0};
};

constexpr bool ParticleRange::Contains(const uint32_t particle) const {
    return particle >= First && particle < First + Count;
}
