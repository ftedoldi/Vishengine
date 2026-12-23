#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/glm.hpp>

/**
 * \brief A light that shines the same way everywhere, as the sun: along the -Z of its entity, whose position does not
 *  matter.
 */
struct VE_COMPONENT(.IsHiddenInInspector = true) DirectionalLight {
    glm::vec3 Diffuse{};
    glm::vec3 Specular{};
    glm::vec3 Ambient{};

    /**
     * \brief How far behind the active camera, against the direction of the light, the shadows are seen from, in world
     *  units.
     */
    float ShadowDistance{100.f};

    /**
     * \brief Half the width and the height of the area that has shadows, in world units. The active camera is in the
     *  middle.
     */
    VE_FIELD(.Min = 1.f, .Max = 1000.f)
    float ShadowHalfExtent{50.f};

    /**
     * \brief How far from where the shadows are seen from they begin, along the direction of the light, in world
     *  units.
     */
    float ShadowNearPlane{1.f};

    /**
     * \brief How far they end. At least twice ShadowDistance, to cover as much beyond the camera as before it.
     */
    float ShadowFarPlane{200.f};
};
