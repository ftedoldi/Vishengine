#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/vec3.hpp>

/**
 * \brief What is behind the scene, and lights it from every direction. It is read in every frame, and saved with the scene.
 */
struct SkySettings {
    /**
     * \brief The light that comes from every direction, as a display shows it, from 0 to 1, and not linear.
     */
    VE_FIELD(.Tooltip = "The light that comes from all around, also where the other lights do not reach", .IsColor = true)
    glm::vec3 Color{0.6f};
};
