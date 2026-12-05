#pragma once

#include <glm/vec2.hpp>

#include <cstdint>

// Which particles of a cloth are fixed, and follow its entity.
enum class ClothPins : uint8_t {
    // The two ends of the edge at its entity: it hangs in folds.
    Corners,
    // The whole edge at its entity: a curtain, a flag.
    Edge,
    // Nothing holds it: it falls.
    None,
};

// A cloth held by its entity: a grid of particles linked by distance constraints. PhysicsSystem makes it flat, in the plane of the X and Z
// axes of the entity: an edge along X, centered on the entity, and from there towards Z. It is made again when this component is
// replaced (with PhysicsFactory, or registry.replace()): writing into it afterwards does nothing.
struct Cloth {
    // In meters: of the edge along X, and from it along Z.
    glm::vec2 Size{2.f, 2.f};

    // How many squares the grid has along X and along Z: one more particle than this along each.
    glm::uvec2 Segments{20, 20};

    // Of the whole cloth, in kilograms.
    float Mass{0.5f};

    ClothPins Pins{ClothPins::Corners};

    // Of the sides of the squares, see DistanceConstraint: 0 does not stretch.
    float StretchCompliance{0.f};

    // Of the diagonals of the squares: how easily a square becomes a rhombus.
    float ShearCompliance{0.01f};

    // Between each particle and the second next one along X and along Z: how easily it folds. A fold of 90 degrees shortens that distance
    // by 6 cm with the default sizes, and a particle weighs 0.01 N: with 1 m/N, it folds under its own weight.
    float BendCompliance{1.f};

    // Half its thickness: how far from the floor, or from other things, it lies. 0: it goes through everything.
    float Radius{0.02f};

    // Whether it is kept out of itself where it folds: its particles then stay as far from each other as the shorter side of its
    // squares, which is much more than it is thick (a particle that came closer would go through the square that four others make,
    // where there is nothing: only the particles collide). Without it the cloth goes through itself, and costs less: with it all its
    // particles look around them in every substep.
    // A cloth that is across itself stays so, so it is kept from getting there: its particles go no faster than a fifth of the
    // shorter side of its squares in a substep (12 m/s with squares of 10 cm and 10 substeps: it falls no faster), and what its
    // entity does faster than a quarter of that carries the cloth as a whole, as it is, instead of pulling it by its pins. An
    // entity that jumps takes its cloth with it.
    bool CollidesWithItself{true};

    // Simulated on the GPU instead of the CPU: see PhysicsSystem. For many objects that the game does not read, as an effect.
    bool IsOnGpu{false};
};
