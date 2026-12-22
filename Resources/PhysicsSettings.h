#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief How the physics simulates. It is read in every frame.
 */
struct PhysicsSettings {
    /**
     * \brief The acceleration that everything falls with, in meters per second squared.
     */
    glm::vec3 Gravity{0.f, -9.81f, 0.f};

    /**
     * \brief In how many substeps a step is divided, at least. With more the constraints are stiffer and the motion
     *  more accurate, and a step costs more.
     */
    uint32_t Substeps{10};

    /**
     * \brief The most substeps that a step is divided in, when a collider is too fast for an object that is kept out
     *  of itself: the step costs as much more. With no more than Substeps, every step has those.
     */
    uint32_t MaxSubsteps{30};

    /**
     * \brief Where the origin of the physics is, in the world: it is precise within a few hundred meters of it. What
     *  is simulated stays where it is when this changes.
     */
    glm::vec3 Origin{0.f};

    /**
     * \brief How much of the speed of an impact a contact gives back: 0 does not bounce, 1 bounces back as fast as it
     *  came.
     */
    float Restitution{0.f};

    /**
     * \brief How hard a contact holds what slides along it: 0 is ice, 0.5 wood on wood, 1 rubber.
     */
    float Friction{0.5f};

    /**
     * \brief Whether the views that show debug lines show the physics: a line along each constraint, a cross on each
     *  particle that collides, a grid on each plane, the outline of each solid.
     */
    bool DrawDebugLines{false};
};
