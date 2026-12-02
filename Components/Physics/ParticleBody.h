#pragma once

#include "Physics/ParticleRange.h"

// Where the particles and the constraints of an entity are in the solver of PhysicsSystem, which adds this component when it makes them,
// and frees them when it goes.
struct ParticleBody {
    ParticleRange Particles{};

    ConstraintRange Constraints{};
};
