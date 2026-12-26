#pragma once

#include "Rendering/SunLight.h"
#include "Resources/SkySettings.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

/**
 * \brief What the shaders are told of the sky: the block PushConstants of Sky.glsl (std140).
 */
struct SkyData {
    /**
     * \brief Of a sky of one color: the light that comes from every direction, linear.
     */
    glm::vec3 Color{};

    /**
     * \brief One of VE::SkyKinds.
     */
    uint32_t Kind{};

    /**
     * \brief Of an atmosphere, from here on: the irradiance that the sun gives outside of the air.
     */
    glm::vec3 SunIrradiance{};

    /**
     * \brief How much dust there is in the air: 1 on a clear day.
     */
    float Haze{1.f};

    /**
     * \brief Where the sun is, of length 1.
     */
    glm::vec3 ToSun{0.f, 1.f, 0.f};
    float Padding0{};

    /**
     * \brief How much of the light the ground sends back, linear.
     */
    glm::vec3 GroundAlbedo{};
    float Padding1{};

    bool operator==(const SkyData&) const = default;
};

static_assert(offsetof(SkyData, Kind) == 12 && offsetof(SkyData, SunIrradiance) == 16 && offsetof(SkyData, ToSun) == 32 && offsetof(SkyData, GroundAlbedo) == 48,
              "SkyData must match its std140 layout in Sky.glsl");

/**
 * \brief Finds what the shaders are told of the sky of a scene.
 * \param settings What the sky is.
 * \param sun The light that is its sun. Without one an atmosphere is dark.
 * \return The data, which are the same as long as the sky is.
 */
[[nodiscard]] SkyData MakeSkyData(const SkySettings& settings, const std::optional<VE::Scene::SunLight>& sun);

/**
 * \brief Finds what the air does to the light of the sun on the ground: under a low sun it is redder and fainter.
 * \param settings What the sky is.
 * \param sunCosine The cosine of the angle between the sun and the vertical: 1 when it is overhead.
 * \return What to multiply its light by: 1 when it is overhead, and always for a sky of one color.
 */
[[nodiscard]] glm::vec3 FindSunTint(const SkySettings& settings, float sunCosine);
