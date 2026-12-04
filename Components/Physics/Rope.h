#pragma once

#include <cstdint>

// A rope that hangs from its entity: a chain of particles linked by distance constraints, the first one fixed where the entity is. It is
// made straight, along the X axis of the entity, by PhysicsSystem, and made again when this component is replaced (with PhysicsFactory,
// or registry.replace()): writing into it afterwards does nothing.
struct Rope {
    float Length{2.f};

    uint32_t Segments{20};

    // Of the whole rope, in kilograms.
    float Mass{0.5f};

    // Of each segment, see DistanceConstraint: 0 does not stretch.
    float Compliance{0.f};

    // Half its thickness: how far from the floor, or from other things, it lies. 0: it goes through everything.
    float Radius{0.02f};
};
