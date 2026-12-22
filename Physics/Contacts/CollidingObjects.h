#pragma once

#include "Physics/Particles/ParticleCollision.h"

#include <cstdint>
#include <span>

/**
 * \brief The largest sizes that particles collide with, in meters.
 */
struct CollisionSizes {
    /**
     * \brief The radius of the largest particle.
     */
    float Radius{0.f};

    /**
     * \brief The largest distance that the particles of an object are kept from each other: see
     *  ParticleCollision::SelfDistance.
     */
    float SelfDistance{0.f};
};

/**
 * \brief Counts the objects of a solver by how they collide, to tell whether any two particles can touch.
 */
class CollidingObjects {
public:
    /**
     * \brief Counts an object that is added.
     * \param collision How the particles of the object collide.
     * \param particleCount How many particles the object has.
     */
    void Add(ParticleCollision collision, uint32_t particleCount);

    /**
     * \brief Counts an object no more.
     * \param collision How the particles of the object collide, the same as when it was added.
     * \param particleCount How many particles the object has.
     */
    void Remove(ParticleCollision collision, uint32_t particleCount);

    /**
     * \brief Tells whether any two particles can touch each other.
     * \return Whether there are two that collide with each other, wherever they are.
     */
    [[nodiscard]] bool CanParticlesTouch() const;

    /**
     * \brief Tells whether there are particles that collide only with the ones of other objects, such as the ones of a
     *  rope.
     * \return Whether there are any.
     */
    [[nodiscard]] bool HasGroupedParticles() const;

    /**
     * \brief Finds the largest sizes of the objects that are there now.
     * \param radii The radii of all the particles of the solver, in meters, 0 for the free places.
     * \param selfDistances How far all the particles of the solver are kept from the others of their object, in
     *  meters, 0 for the free places.
     * \return The largest sizes, 0 when no object has one.
     */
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
