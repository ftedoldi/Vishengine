#pragma once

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
struct Cloth {
    /**
     * \brief The length of the edge at the entity, along X, and how long the cloth is from there along Z, in meters.
     */
    glm::vec2 Size{2.f, 2.f};

    /**
     * \brief How many squares the cloth has along X and along Z, at least 1. There is a particle at each of their
     *  corners.
     */
    glm::uvec2 Segments{20, 20};

    /**
     * \brief The mass of the whole cloth, in kilograms, more than 0.
     */
    float Mass{0.5f};

    ClothPins Pins{ClothPins::Corners};

    /**
     * \brief How much the sides of the squares stretch, in meters per newton: 0 does not stretch.
     */
    float StretchCompliance{0.f};

    /**
     * \brief How easily a square becomes a rhombus, in meters per newton: 0 does not.
     */
    float ShearCompliance{0.01f};

    /**
     * \brief How easily the cloth folds, in meters per newton: 0 is the stiffest.
     */
    float BendCompliance{1.f};

    /**
     * \brief Half the thickness of the cloth, in meters: how far from the floor, or from other things, it lies. With 0
     *  it goes through everything.
     */
    float Radius{0.02f};

    /**
     * \brief Whether the cloth is kept out of itself where it folds, at the shorter side of its squares. It costs
     *  more. See Docs/Physics.md.
     */
    bool CollidesWithItself{true};

    /**
     * \brief Whether the cloth is simulated on the GPU, for effects that the game does not read. It then does not
     *  touch the objects that are simulated on the CPU.
     */
    bool IsOnGpu{false};
};
