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

// A cloth held by its entity: a grid of particles in its XZ plane. Made again when replaced (PhysicsFactory,
// registry.replace()): writing into it does nothing. See Docs/Physics.md.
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

    // Between each particle and the second next one: how easily it folds.
    float BendCompliance{1.f};

    // Half its thickness: how far from the floor, or from other things, it lies. 0: it goes through everything.
    float Radius{0.02f};

    // Kept out of itself where it folds, at the shorter side of its squares. Costs more. See Docs/Physics.md.
    bool CollidesWithItself{true};

    // Simulated on the GPU instead of the CPU, for effects the game does not read.
    bool IsOnGpu{false};
};
