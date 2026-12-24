#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/glm.hpp>

/**
 * \brief A light that shines the same way everywhere, as the sun: along the -Z of its entity, whose position does not
 *  matter.
 */
struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::DirectionalLight) DirectionalLight {
    /**
     * \brief The colors are as a display shows them, from 0 to 1, and not linear.
     */
    VE_FIELD(.IsColor = true)
    glm::vec3 Diffuse{};

    VE_FIELD(.IsColor = true)
    glm::vec3 Specular{};

    VE_FIELD(.IsColor = true)
    glm::vec3 Ambient{};

    /**
     * \brief How many times the light shines as its colors say: more than 1 for one that is brighter than white.
     */
    VE_FIELD(.Tooltip = "How many times it shines as its colors say", .Speed = 0.01f, .Min = 0.f, .Max = 1000.f, .Format = "%.2f")
    float Intensity{1.f};

    /**
     * \brief How far behind the active camera, against the direction of the light, the shadows are seen from, in world
     *  units.
     */
    VE_FIELD(.Label = "Distance", .Tooltip = "How far behind the camera the shadows are seen from", .Speed = 0.5f, .Min = 0.f, .Max = 1000.f,
             .Format = "%.1f", .Group = "Shadows")
    float ShadowDistance{100.f};

    /**
     * \brief Half the width and the height of the area that has shadows, in world units. The active camera is in the
     *  middle.
     */
    VE_FIELD(.Label = "Half extent", .Tooltip = "Half the size of the area that has shadows", .Speed = 0.5f, .Min = 1.f, .Max = 1000.f,
             .Format = "%.1f", .Group = "Shadows")
    float ShadowHalfExtent{50.f};

    /**
     * \brief How far from where the shadows are seen from they begin, along the direction of the light, in world
     *  units.
     */
    VE_FIELD(.Label = "Near plane", .Speed = 0.1f, .Min = 0.01f, .Max = 5000.f, .Below = "ShadowFarPlane", .Format = "%.2f", .Group = "Shadows")
    float ShadowNearPlane{1.f};

    /**
     * \brief How far they end. At least twice ShadowDistance, to cover as much beyond the camera as before it.
     */
    VE_FIELD(.Label = "Far plane", .Speed = 0.5f, .Min = 0.01f, .Max = 5000.f, .Above = "ShadowNearPlane", .Format = "%.1f", .Group = "Shadows")
    float ShadowFarPlane{200.f};
};
