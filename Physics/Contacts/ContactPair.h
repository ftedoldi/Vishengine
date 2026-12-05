#pragma once

#include <cstdint>
#include <span>

// Two particles that may touch during the current step: found by the ContactFinder, pushed apart by the ContactSolver.
struct ContactPair {
    uint32_t First{};

    uint32_t Second{};

    // How far from each other they are kept. 0: as far as their radii say.
    float Distance{0.f};
};

// What the ContactFinder found for a step, for its substeps.
struct FoundContacts {
    std::span<const ContactPair> Pairs{};

    // The particles with a radius, in the order of their indices.
    std::span<const uint32_t> CollidingParticles{};
};
