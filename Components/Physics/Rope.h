#pragma once

#include <cstdint>

// A rope that hangs from its entity: a chain of particles, the first fixed. Made again when replaced (PhysicsFactory,
// registry.replace()): writing into it does nothing. See Docs/Physics.md.
struct Rope {
    float Length{2.f};

    uint32_t Segments{20};

    // Of the whole rope, in kilograms.
    float Mass{0.5f};

    // Of each segment, see DistanceConstraint: 0 does not stretch.
    float Compliance{0.f};

    // Half its thickness: how far from the floor, or from other things, it lies. 0: it goes through everything.
    float Radius{0.02f};

    // Kept out of itself where it coils, at the length of a segment. Costs more. See Docs/Physics.md.
    bool CollidesWithItself{false};

    // Simulated on the GPU instead of the CPU, for effects the game does not read.
    bool IsOnGpu{false};
};
