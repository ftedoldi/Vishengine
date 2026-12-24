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
     * \brief How far from the active camera there are shadows, in world units. The less it is, the finer they are.
     */
    VE_FIELD(.Label = "Range", .Tooltip = "How far from the camera there are shadows: the less, the finer they are", .Speed = 0.5f, .Min = 1.f,
             .Max = 5000.f, .Format = "%.1f", .Group = "Shadows")
    float ShadowRange{100.f};
};
