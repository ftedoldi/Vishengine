#pragma once

#include <cstdint>

/**
 * \brief A rope that hangs from its entity, made straight along its X. Made again when replaced (PhysicsFactory,
 *  registry.replace()): writing into it does nothing. See Docs/Physics.md.
 */
struct Rope {
    /**
     * \brief The length of the rope, in meters, more than 0.
     */
    float Length{2.f};

    /**
     * \brief How many straight parts the rope has, at least 1. There is a particle at each of their ends.
     */
    uint32_t Segments{20};

    /**
     * \brief The mass of the whole rope, in kilograms, more than 0.
     */
    float Mass{0.5f};

    /**
     * \brief How much each segment stretches, in meters per newton: 0 does not stretch.
     */
    float Compliance{0.f};

    /**
     * \brief Half the thickness of the rope, in meters: how far from the floor, or from other things, it lies. With 0
     *  it goes through everything.
     */
    float Radius{0.02f};

    /**
     * \brief Whether the rope is kept out of itself where it coils, at the length of a segment. It costs more. See
     *  Docs/Physics.md.
     */
    bool CollidesWithItself{false};

    /**
     * \brief Whether the rope is simulated on the GPU, for effects that the game does not read. It then does not touch
     *  the objects that are simulated on the CPU.
     */
    bool IsOnGpu{false};
};
