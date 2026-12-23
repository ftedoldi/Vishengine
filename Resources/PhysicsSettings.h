#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief How the physics simulates. It is read in every frame, and saved with the scene.
 */
struct PhysicsSettings {
    /**
     * \brief The acceleration that everything falls with, in meters per second squared.
     */
    VE_FIELD(.Tooltip = "The acceleration that everything falls with, in m/s\u00B2", .Format = "%.2f")
    glm::vec3 Gravity{0.f, -9.81f, 0.f};

    /**
     * \brief In how many substeps a step is divided, at least. With more the constraints are stiffer and the motion
     *  more accurate, and a step costs more.
     */
    VE_FIELD(.Tooltip = "In how many parts a step is divided: more is stiffer and more accurate, and costs as much more", .Min = 1.f,
             .Max = 100.f)
    uint32_t Substeps{10};

    /**
     * \brief The most substeps that a step is divided in, when a collider is too fast for an object that is kept out
     *  of itself: the step costs as much more. With no more than Substeps, every step has those.
     */
    VE_FIELD(.Label = "Max substeps", .Tooltip = "Up to how many in a step where a collider goes faster than a cloth that collides with "
                                                 "itself can follow. No more than Substeps: never",
             .Min = 1.f, .Max = 100.f)
    uint32_t MaxSubsteps{30};

    /**
     * \brief Where the origin of the physics is, in the world: it is precise within a few hundred meters of it. What
     *  is simulated stays where it is when this changes.
     */
    VE_FIELD(.Tooltip = "Where the physics is most precise: within a few hundred meters of it", .Format = "%.1f")
    glm::vec3 Origin{0.f};

    /**
     * \brief How much of the speed of an impact a contact gives back: 0 does not bounce, 1 bounces back as fast as it
     *  came.
     */
    VE_FIELD(.Tooltip = "How much of the speed of an impact a contact gives back: 0 does not bounce", .Speed = 0.005f, .Min = 0.f, .Max = 1.f,
             .Format = "%.2f")
    float Restitution{0.f};

    /**
     * \brief How hard a contact holds what slides along it: 0 is ice, 0.5 wood on wood, 1 rubber.
     */
    VE_FIELD(.Tooltip = "How hard a contact holds what slides along it: 0 is ice, 0.5 wood on wood, 1 rubber", .Speed = 0.005f, .Min = 0.f,
             .Max = 2.f, .Format = "%.2f")
    float Friction{0.5f};
};
