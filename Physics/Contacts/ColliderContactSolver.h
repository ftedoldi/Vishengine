#pragma once

#include "Core/ThreadPool.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Contacts/ContactSubstep.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Solves the contacts of the particles with the planes and the solids in a substep.
 */
class ColliderContactSolver {
public:
    /**
     * \brief Makes the solver.
     * \param threadPool The threads that share the particles, null to do everything in the calling thread. It outlives the
     *  solver.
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
    // How a particle is in a plane or in a solid.
    struct Overlap {
        // Out of the collider.
        glm::vec3 Normal{};

        // Between the two surfaces: less than 0.
        float Separation{};

        // Of the surface of the collider, where the particle is: along the normal, and in all.
        float NormalSpeed{};

        glm::vec3 Velocity{0.f};
    };

    // A particle that a collider pushed out.
    struct Contact {
        uint32_t Particle{};

        glm::vec3 Normal{};

        // Seen from the collider, before the push. Negative: getting closer.
        float SpeedBefore{};

        // Of the collider, along the normal.
        float ColliderSpeed{};
    };

    // What touched is added to contacts, as in the next two.
    static void _solvePlanes(const ContactSubstep& substep, std::span<const uint32_t> particles, const MovingPlanes& planes, std::vector<Contact>& contacts);

    static void _solveSolids(const ContactSubstep& substep, std::span<const uint32_t> particles, const MovingSolids& solids, std::vector<Contact>& contacts);

    // The particle takes all the correction.
    static void _pushOut(const ContactSubstep& substep, uint32_t particle, const Overlap& overlap, std::vector<Contact>& contacts);

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    // What touched in the last substep, for each chunk of particles. The ones after _chunkCount are kept for their memory.
    std::vector<std::vector<Contact>> _chunkContacts{};

    std::size_t _chunkCount{0};
};
