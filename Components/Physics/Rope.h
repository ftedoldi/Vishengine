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

    // Whether it is kept out of itself where it coils and crosses: its particles then stay as far from each other as a segment is
    // long, which is more than it is thick (only the particles collide: closer than that, one would go between two others). As a
    // Cloth that collides with itself: its particles then go no faster than a fifth of a segment in a substep (12 m/s with
    // segments of 10 cm and 10 substeps), so the end of a rope that whips is slower than it would be, and what its entity does
    // faster than a quarter of that carries the rope as a whole.
    bool CollidesWithItself{false};

    // Simulated on the GPU instead of the CPU: see PhysicsSystem. For many objects that the game does not read, as an effect.
    bool IsOnGpu{false};
};
