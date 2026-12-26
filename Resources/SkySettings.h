#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief What a sky is made of.
 */
enum class SkyKind : uint8_t {
    /**
     * \brief The same light comes from every direction.
     */
    Color,

    /**
     * \brief The air of the Earth, lit by the directional light that casts the shadows: day, sunset and night follow it.
     */
    Atmosphere,
};

/**
 * \brief What is behind the scene, and lights it from every direction. It is read in every frame, and saved with the scene.
 */
struct SkySettings {
    VE_FIELD(.Tooltip = "One color, or the air of the Earth lit by the directional light that casts the shadows")
    SkyKind Kind{SkyKind::Atmosphere};

    /**
     * \brief Of a sky of one color: the light that comes from every direction, as a display shows it, from 0 to 1, and not linear.
     */
    VE_FIELD(.Tooltip = "Of a sky of one color: the light that comes from all around, also where the other lights do not reach", .IsColor = true)
    glm::vec3 Color{0.6f};

    /**
     * \brief Of an atmosphere: how much dust there is in the air.
     */
    VE_FIELD(.Tooltip = "Of an atmosphere: how much dust there is in the air. 1 is a clear day", .Speed = 0.02f, .Min = 0.f, .Max = 50.f, .Format = "%.2f")
    float Haze{1.f};

    /**
     * \brief Of an atmosphere: the color of the ground around the scene, which is seen below the horizon and lights from below. As
     *  a display shows it, from 0 to 1.
     */
    VE_FIELD(.Label = "Ground", .Tooltip = "Of an atmosphere: the color of the ground around the scene, below the horizon", .IsColor = true)
    glm::vec3 GroundColor{0.58f};
};
