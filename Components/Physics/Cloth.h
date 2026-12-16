#pragma once

#include "Components/Physics/PhysicsFieldInfos.h"
#include "Core/Reflection/Annotations.h"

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
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) Cloth {
    // In meters: of the edge along X, and from it along Z.
    VE_FIELD(.Tooltip = "Of the edge at its entity, along X, and from that edge, along Z", .Speed = 0.01f, .Min = 0.01f, .Max = 1000.f,
             .Format = "%.2f m", .Axes = "XZ")
    glm::vec2 Size{2.f, 2.f};

    // How many squares the grid has along X and along Z: one more particle than this along each.
    VE_FIELD(.Label = "Squares", .Tooltip = "Along X and along Z", .Min = 1.f, .Max = 500.f, .Axes = "XZ")
    glm::uvec2 Segments{20, 20};

    // Of the whole cloth, in kilograms.
    VE_FIELD(.Speed = 0.01f, .Min = 0.001f, .Max = 10000.f, .Format = "%.3f kg")
    float Mass{0.5f};

    VE_FIELD(.Tooltip = "What its entity holds: the two ends of the edge, all of it, or nothing")
    ClothPins Pins{ClothPins::Corners};

    // Of the sides of the squares, see DistanceConstraint: 0 does not stretch.
    VE_FIELD(.Label = "Stretch", .Tooltip = "Of the sides of the squares: 0 does not stretch", .Speed = 0.0001f, .Min = 0.f, .Max = 100.f,
             .Format = "%.4f m/N", .Group = "Compliance")
    float StretchCompliance{0.f};

    // Of the diagonals of the squares: how easily a square becomes a rhombus.
    VE_FIELD(.Label = "Shear", .Tooltip = "Of the diagonals of the squares: how easily a square becomes a rhombus", .Speed = 0.0001f,
             .Min = 0.f, .Max = 100.f, .Format = "%.4f m/N", .Group = "Compliance")
    float ShearCompliance{0.01f};

    // Between each particle and the second next one: how easily it folds.
    VE_FIELD(.Label = "Bend", .Tooltip = "How easily it folds", .Speed = 0.01f, .Min = 0.f, .Max = 1000.f, .Format = "%.2f m/N",
             .Group = "Compliance")
    float BendCompliance{1.f};

    // Half its thickness: how far from the floor, or from other things, it lies. 0: it goes through everything.
    VE_FIELD(.Tooltip = "Half its thickness. 0: it goes through everything", .Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.3f m")
    float Radius{0.02f};

    // Kept out of itself where it folds, at the shorter side of its squares. Costs more. See Docs/Physics.md.
    VE_FIELD(.Tooltip = "Kept out of itself where it folds: it is then as thick as its squares there, and no faster than a fifth of a "
                        "square in a substep")
    bool CollidesWithItself{true};

    // Simulated on the GPU instead of the CPU, for effects the game does not read.
    VE_FIELD_AS(VE::PhysicsFields::OnGpu)
    bool IsOnGpu{false};
};
