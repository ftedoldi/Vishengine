#pragma once

#include "Core/Reflection/Annotations.h"

#include <cstdint>

/**
 * \brief A rope that hangs from its entity, made straight along its X. Made again when replaced (PhysicsFactory,
 *  registry.replace()): writing into it does nothing. See Docs/Physics.md.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Physics) Rope {
    /**
     * \brief The length of the rope, in meters, more than 0.
     */
    VE_FIELD(.Speed = 0.01f, .Min = 0.01f, .Max = 1000.f, .Format = "%.2f m")
    float Length{2.f};

    /**
     * \brief How many straight parts the rope has, at least 1. There is a particle at each of their ends.
     */
    VE_FIELD(.Min = 1.f, .Max = 2000.f)
    uint32_t Segments{20};

    /**
     * \brief The mass of the whole rope, in kilograms, more than 0.
     */
    VE_FIELD(.Speed = 0.01f, .Min = 0.001f, .Max = 10000.f, .Format = "%.3f kg")
    float Mass{0.5f};

    /**
     * \brief How much each segment stretches, in meters per newton: 0 does not stretch.
     */
    VE_FIELD(.Tooltip = "How much each segment stretches: 0 does not", .Speed = 0.0001f, .Min = 0.f, .Max = 100.f, .Format = "%.4f m/N")
    float Compliance{0.f};

    /**
     * \brief Half the thickness of the rope, in meters: how far from the floor, or from other things, it lies. With 0
     *  it goes through everything.
     */
    VE_FIELD(.Tooltip = "Half its thickness. 0: it goes through everything", .Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.3f m")
    float Radius{0.02f};

    /**
     * \brief Whether the rope is kept out of itself where it coils, at the length of a segment. It costs more. See
     *  Docs/Physics.md.
     */
    VE_FIELD(.Tooltip = "Kept out of itself where it coils: it is then as thick as its segments are long there, and no faster than a "
                        "fifth of a segment in a substep")
    bool CollidesWithItself{false};
};
