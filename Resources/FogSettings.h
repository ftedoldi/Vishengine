#pragma once

#include "Core/Reflection/Annotations.h"

/**
 * \brief The fog of a scene, whose color is the one of the sky behind it. It is read in every frame, and saved with the scene.
 */
struct FogSettings {
    /**
     * \brief How thick the fog is at its height, for each world unit. Without any there is no fog.
     */
    VE_FIELD(.Tooltip = "How thick the fog is at its height. With 0.01 a third of what is 100 meters away is still seen, with 0 there is no fog", .Speed = 0.0002f, .Min = 0.f, .Max = 10.f, .Format = "%.4f")
    float Density{0.f};

    /**
     * \brief Where the fog is as thick as its density says, in world units.
     */
    VE_FIELD(.Tooltip = "Where the fog is as thick as its density says: it is thicker below and thinner above", .Speed = 0.1f, .Format = "%.1f")
    float Height{0.f};

    /**
     * \brief How fast the fog thins out with the height: after 1 divided by this, about a third is left. With 0 it is the same everywhere.
     */
    VE_FIELD(.Label = "Height falloff", .Tooltip = "How fast it thins out with the height: with 0.1 a third is left 10 meters above. With 0 it is the same everywhere",
             .Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.3f")
    float HeightFalloff{0.f};
};
