#pragma once

#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/SearchedParticles.h"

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
     * \brief Finds the particles that a plane or a solid may stop. The ones of the step before are forgotten.
     * \param searched The particles.
     * \param planes The planes, which know where they are and where they go.
     * \param solids The solids, which know where they are and where they go.
     */
    void Find(const SearchedParticles& searched, const MovingPlanes& planes, const MovingSolids& solids);

    /**
     * \brief Adds a particle that another one may stop. Nothing happens when it is already there, when it is still, or
     *  when nothing moves it.
     * \param searched The particles of Find().
     * \param index The index of the particle.
     */
    void Add(const SearchedParticles& searched, uint32_t index);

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

    std::vector<MotionKind> _motionKinds{};

    std::vector<uint32_t> _stoppables{};

    uint32_t _movingLooseCount{0};

    uint32_t _movingGroupedCount{0};
};
