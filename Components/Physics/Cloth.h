#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/vec2.hpp>

#include <cstdint>

/**
 * \brief Which part of a cloth is fixed, and follows its entity.
 */
enum class ClothPins : uint8_t {
    /**
     * \brief The two ends of the edge at the entity: the cloth hangs in folds.
     */
    Corners,

    /**
     * \brief The whole edge at the entity: a curtain, a flag.
     */
    Edge,

    /**
     * \brief Nothing holds the cloth: it falls.
     */
    None,
};

/**
 * \brief A cloth held by its entity, made flat in its XZ plane. Made again when replaced (PhysicsFactory,
 *  registry.replace()): writing into it does nothing. See Docs/Physics.md.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) Cloth {
    /**
     * \brief The length of the edge at the entity, along X, and how long the cloth is from there along Z, in meters.
     */
    VE_FIELD(.Tooltip = "Of the edge at its entity, along X, and from that edge, along Z", .Speed = 0.01f, .Min = 0.01f, .Max = 1000.f,
             .Format = "%.2f m", .Axes = "XZ")
    glm::vec2 Size{2.f, 2.f};

    /**
     * \brief How many squares the cloth has along X and along Z, at least 1. There is a particle at each of their
     *  corners.
     */
    VE_FIELD(.Label = "Squares", .Tooltip = "Along X and along Z", .Min = 1.f, .Max = 500.f, .Axes = "XZ")
    glm::uvec2 Segments{20, 20};

    /**
     * \brief The mass of the whole cloth, in kilograms, more than 0.
     */
    VE_FIELD(.Speed = 0.01f, .Min = 0.001f, .Max = 10000.f, .Format = "%.3f kg")
    float Mass{0.5f};

    VE_FIELD(.Tooltip = "What its entity holds: the two ends of the edge, all of it, or nothing")
    ClothPins Pins{ClothPins::Corners};

    /**
     * \brief How much the sides of the squares stretch, in meters per newton: 0 does not stretch.
     */
    VE_FIELD(.Label = "Stretch", .Tooltip = "Of the sides of the squares: 0 does not stretch", .Speed = 0.0001f, .Min = 0.f, .Max = 100.f,
             .Format = "%.4f m/N", .Group = "Compliance")
    float StretchCompliance{0.f};

    /**
     * \brief How easily a square becomes a rhombus, in meters per newton: 0 does not.
     */
    VE_FIELD(.Label = "Shear", .Tooltip = "Of the diagonals of the squares: how easily a square becomes a rhombus", .Speed = 0.0001f,
             .Min = 0.f, .Max = 100.f, .Format = "%.4f m/N", .Group = "Compliance")
    float ShearCompliance{0.01f};

    /**
     * \brief How easily the cloth folds, in meters per newton: 0 is the stiffest.
     */
    VE_FIELD(.Label = "Bend", .Tooltip = "How easily it folds", .Speed = 0.01f, .Min = 0.f, .Max = 1000.f, .Format = "%.2f m/N",
             .Group = "Compliance")
    float BendCompliance{1.f};

    /**
     * \brief Half the thickness of the cloth, in meters: how far from the floor, or from other things, it lies. With 0
     *  it goes through everything.
     */
    VE_FIELD(.Tooltip = "Half its thickness. 0: it goes through everything", .Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.3f m")
    float Radius{0.02f};

    /**
     * \brief Whether the cloth is kept out of itself where it folds, at the shorter side of its squares. It costs
     *  more. See Docs/Physics.md.
     */
    VE_FIELD(.Tooltip = "Kept out of itself where it folds: it is then as thick as its squares there, and no faster than a fifth of a "
                        "square in a substep")
    bool CollidesWithItself{true};
};
