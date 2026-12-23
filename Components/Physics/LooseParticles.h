#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/vec3.hpp>

/**
 * \brief A block of particles around its entity that nothing links, and that collide with everything: marbles, sand.
 *  Made again when replaced (PhysicsFactory, registry.replace()): writing into it does nothing.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) LooseParticles {
    /**
     * \brief How many particles the block has along the X, the Y and the Z of the entity, at least 1.
     */
    VE_FIELD(.Label = "Particles along", .Tooltip = "The X, Y and Z axes of its entity", .Min = 1.f, .Max = 200.f)
    glm::uvec3 Counts{6, 6, 6};

    /**
     * \brief The radius of each particle, in meters, more than 0.
     */
    VE_FIELD(.Tooltip = "Of each particle", .Speed = 0.001f, .Min = 0.001f, .Max = 10.f, .Format = "%.3f m")
    float Radius{0.1f};

    /**
     * \brief The mass of each particle, in kilograms, more than 0.
     */
    VE_FIELD(.Label = "Mass of each", .Speed = 0.001f, .Min = 0.0001f, .Max = 10000.f, .Format = "%.4f kg")
    float Mass{0.05f};
};
