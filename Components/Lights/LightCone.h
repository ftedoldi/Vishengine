#pragma once

#include "Core/Reflection/Annotations.h"

/**
 * \brief Makes the PointLight of the same entity a spot light: it shines only in a cone around the -Z of the entity.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Light, .Description = "The point light shines only in a cone around its -Z: a spot light") LightCone {
    /**
     * \brief How far from the middle of the cone the light is still full, in degrees.
     */
    VE_FIELD(.Label = "Inner angle", .Tooltip = "How far from its middle the light is still full", .Speed = 0.2f, .Min = 0.f, .Max = 180.f,
             .Below = "OuterAngle", .Format = "%.1f°")
    float InnerAngle{20.f};

    /**
     * \brief How far from the middle of the cone there is light, in degrees: it fades from the inner angle to this one.
     */
    VE_FIELD(.Label = "Outer angle", .Tooltip = "How far from its middle there is light", .Speed = 0.2f, .Min = 0.1f, .Max = 180.f, .Above = "InnerAngle",
             .Format = "%.1f°")
    float OuterAngle{30.f};
};
