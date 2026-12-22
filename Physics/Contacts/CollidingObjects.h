#pragma once

#include "Physics/Particles/ParticleSolver.h"

#include <cstdint>
#include <span>

/// @brief The largest sizes that particles collide with, in meters.
struct CollisionSizes {
    /// @brief Of the spheres of the particles.
    float Radius{0.f};
    /// @brief How far apart the particles of an object that does not go through itself are kept.
    float SelfDistance{0.f};
};

/// @brief Counts the objects of a solver by how they collide, to tell whether any two particles can touch.
class CollidingObjects {
public:
    /// @param particleCount How many particles the object has.
    void Add(ParticleCollision collision, uint32_t particleCount);

    /// @pre It was added with the same values.
    void Remove(ParticleCollision collision, uint32_t particleCount);

    [[nodiscard]] bool CanParticlesTouch() const;

    /// @brief Whether there are particles that collide with the ones of other objects only, e.g. a rope.
    [[nodiscard]] bool HasGroupedParticles() const;

    /// @param radii Of all the particles of the solver, 0 for the free places. The same for selfDistances.
    [[nodiscard]] CollisionSizes FindLargestSizes(std::span<const float> radii, std::span<const float> selfDistances);

private:
    // The particles that collide with everything.
    uint32_t _looseParticleCount{0};

    // The objects whose particles do not collide with each other, and the ones that are kept out of themselves.
    uint32_t _groupedObjectCount{0};

    uint32_t _selfObjectCount{0};

    CollisionSizes _largest{};

    // An object with one of the largest sizes was removed.
    bool _isLargestStale{false};
};
