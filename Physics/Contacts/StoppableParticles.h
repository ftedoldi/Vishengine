#pragma once

#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/CandidateParticles.h"
#include "Threading/ThreadPool.h"

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Remembers which particles something may stop during a step: they may touch what they would not meet going
 *  straight.
 */
class StoppableParticles {
public:
    /**
     * \brief Makes it, with no particles.
     * \param threadPool The threads that share the particles, null to do everything in the calling thread. It outlives
     *  this.
     */
    explicit StoppableParticles(ThreadPool* threadPool = nullptr);

    /**
     * \brief Finds the particles that a plane or a solid may stop. The ones of the step before are forgotten.
     * \param candidates The particles.
     * \param planes The planes, which know where they are and where they go.
     * \param solids The solids, which know where they are and where they go.
     */
    void Find(const CandidateParticles& candidates, const MovingPlanes& planes, const MovingSolids& solids);

    /**
     * \brief Adds a particle that another one may stop. Nothing happens when it is already there, when it is still, or
     *  when nothing moves it.
     * \param candidates The particles of Find().
     * \param index The index of the particle.
     */
    void Add(const CandidateParticles& candidates, uint32_t index);

    /**
     * \brief Gives the particles that may be stopped.
     * \return The index of each, once, in the order in which they were found. Valid until one is added.
     */
    [[nodiscard]] std::span<const uint32_t> Get() const;

    /**
     * \brief Tells whether a particle is still, or as good as still, during the step.
     * \param index The index of the particle.
     * \return Whether it is.
     */
    [[nodiscard]] bool IsStill(uint32_t index) const;

    /**
     * \brief Tells how many particles without a group are not still.
     * \return The number of the particles.
     */
    [[nodiscard]] uint32_t GetMovingLooseCount() const;

    /**
     * \brief Tells how many particles of the objects are not still.
     * \return The number of the particles.
     */
    [[nodiscard]] uint32_t GetMovingGroupedCount() const;

private:
    // Stoppable: fast, but something on its way may stop it.
    enum class MotionKind : uint8_t { Still, Fast, Stoppable };

    // What a chunk of particles counts.
    struct Findings {
        // The particles that a plane or a solid may stop.
        std::vector<uint32_t> Stopped{};

        uint32_t MovingLooseCount{0};

        uint32_t MovingGroupedCount{0};
    };

    // Writes the motion kind of the particle, and counts it.
    void _findMotion(const CandidateParticles& candidates, uint32_t index, const MovingPlanes& planes, const MovingSolids& solids, Findings& findings);

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    std::vector<MotionKind> _motionKinds{};

    std::vector<uint32_t> _stoppables{};

    uint32_t _movingLooseCount{0};

    uint32_t _movingGroupedCount{0};

    // Scratch memory of Find().
    std::vector<Findings> _findings{};
};
