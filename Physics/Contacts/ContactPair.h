#pragma once

#include <cstdint>
#include <span>

/**
 * \brief Two particles, given by their indices, that may touch each other during the current step.
 */
struct ContactPair {
    uint32_t First{};

    uint32_t Second{};

    /**
     * \brief How far from each other the particles are kept, in meters. 0 is as far as their radii say.
     */
    float Distance{0.f};
};

/**
 * \brief What may touch what during a step.
 */
struct FoundContacts {
    std::span<const ContactPair> Pairs{};

    /**
     * \brief The indices of the particles that have a radius, from the smallest to the largest: they may touch the
     *  planes and the solids.
     */
    std::span<const uint32_t> CollidingParticles{};
};
