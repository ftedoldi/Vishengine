#pragma once

#include "Physics/Particles/ParticleRange.h"

/**
 * \brief Where the particles and the constraints of an entity are in the simulation. Only the physics adds it, and
 *  they go with it.
 */
struct ParticleBody {
    ParticleRange Particles{};

    ConstraintRange Constraints{};
};
