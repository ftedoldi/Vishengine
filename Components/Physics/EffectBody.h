#pragma once

#include "Physics/Particles/ParticleRange.h"

/**
 * \brief Where the particles and the constraints of an entity are among the ones of the effects. Only the physics
 *  effects add it, and they go with it.
 */
struct EffectBody {
    ParticleRange Particles{};

    ConstraintRange Constraints{};
};
