#pragma once

#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ContactSubstep.h"
#include "Threading/ThreadPool.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief A particle that a collider pushed out in a substep.
 */
struct ColliderContact {
    uint32_t Particle{};

    /**
     * \brief Out of the collider.
     */
    glm::vec3 Normal{};

    /**
     * \brief How fast the particle went away from the collider before the push, along the normal, in meters per second.
     *  Less than 0 when it was getting closer.
     */
    float SpeedBefore{};

    /**
     * \brief How fast the surface of the collider goes along the normal, in meters per second.
     */
    float ColliderSpeed{};
};

/**
 * \brief Solves the contacts of the particles with the planes and the solids in a substep.
 */
class ColliderContactSolver {
public:
    /**
     * \brief Makes the solver.
     * \param threadPool The threads that share the particles, null to do everything in the calling thread. It outlives
     *  the solver.
     */
    explicit ColliderContactSolver(ThreadPool* threadPool = nullptr);

    /**
     * \brief Takes the particles out of the colliders, with friction. What touched is kept for SolveVelocities().
     * \param substep The substep. The particles have already moved in it.
     * \param particles The indices of the particles that may touch the colliders, each once.
     * \param planes The planes, where they are in the substep.
     * \param solids The solids, where they are in the substep.
     */
    void Solve(const ContactSubstep& substep, std::span<const uint32_t> particles, const MovingPlanes& planes, const MovingSolids& solids);

    /**
     * \brief Makes the particles that touched bounce.
     * \param velocities The velocities of the particles, in meters per second, at the end of the substep.
     * \param bounce How they bounce.
     */
    void SolveVelocities(std::span<glm::vec3> velocities, ContactBounce bounce) const;

private:
    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    // What touched in the last substep, for each chunk of particles: the first _chunkCount. The others keep their memory.
    std::vector<std::vector<ColliderContact>> _contacts{};

    std::size_t _chunkCount{0};
};
