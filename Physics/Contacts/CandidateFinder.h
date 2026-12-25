#pragma once

#include "DataStructures/Box.h"
#include "Physics/Contacts/CandidateParticles.h"
#include "Physics/Particles/ParticleArrays.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Finds the candidates, the particles that may touch another one during a step: all the ones without a group, and
 *  the ones of an object that something else comes near.
 */
class CandidateFinder {
public:
    /**
     * \brief Chooses the particles for a step, before it begins.
     * \param particles The particles, where they are when the step begins.
     * \param usedEnd One past the last place that holds a particle: the places from there on are free.
     * \param fixedParticleMoves The fixed particles that go somewhere during the step.
     * \param slack How much further than its motion a particle may go in the step, in meters.
     * \param deltaSeconds The time that passes in the step, in seconds.
     * \return The particles that were chosen, none when less than two collide. Valid until the next ones are chosen.
     */
    CandidateParticles Choose(const ParticleArrays& particles, std::size_t usedEnd, std::span<const FixedParticleMove> fixedParticleMoves, float slack, float deltaSeconds);

    /**
     * \brief Gives the particles that have a radius.
     * \return Their indices, from the smallest to the largest. Valid until the next ones are chosen.
     */
    [[nodiscard]] std::span<const uint32_t> GetCollidingParticles() const;

    /**
     * \brief Tells how many particles were chosen for the last step.
     * \return The number of the particles.
     */
    [[nodiscard]] std::size_t GetCandidateParticleCount() const;

private:
    // An object, or consecutive particles without a group: where they may be during the step.
    struct SweptObject {
        Box Bounds{};

        // Of the other objects it meets. Only for a grouped object.
        Box Partners{};

        // In _collidingParticles.
        uint32_t First{};

        uint32_t Count{};

        // Its particles do not collide with each other.
        bool IsGrouped{};

        // One of those objects is grouped too.
        bool MeetsGrouped{};

        void Meet(const SweptObject& other);
    };

    // Returns the largest radius.
    float _collectMotions(const ParticleArrays& particles, std::size_t usedEnd, std::span<const FixedParticleMove> fixedParticleMoves, float deltaSeconds);

    // Returns whether any of them is grouped.
    bool _sweepObjects(const ParticleArrays& particles, float slack);

    void _findPartners();

    void _keepParticlesNearPartners(const ParticleArrays& particles, float slack);

    // Where a particle may be during the step, and touch another one. By its index in _collidingParticles.
    [[nodiscard]] Box _sweptBoxOf(const ParticleArrays& particles, uint32_t index, float slack) const;

    std::vector<uint32_t> _collidingParticles{};

    // The ones of _collidingParticles that are chosen.
    std::vector<uint32_t> _candidateParticles{};

    // Of _collidingParticles, then of _candidateParticles.
    std::vector<glm::vec3> _motions{};

    // See CandidateParticles::NearObjects.
    std::vector<uint8_t> _nearObjects{};

    std::vector<SweptObject> _sweptObjects{};

    // Sorted by where they begin along X.
    std::vector<uint32_t> _objectOrder{};
};
