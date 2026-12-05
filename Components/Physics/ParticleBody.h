#pragma once

#include "Physics/Particles/ParticleRange.h"

// Where the particles and the constraints of an entity are in a solver of PhysicsSystem, which adds this component when it makes them,
// and frees them when it goes.
struct ParticleBody {
    ParticleRange Particles{};

    ConstraintRange Constraints{};

    // In which of the two solvers of PhysicsSystem: the ranges of one mean nothing in the other.
    bool IsOnGpu{false};
};
