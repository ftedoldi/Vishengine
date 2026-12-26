#include "Atmosphere.h"

#include "Shaders/GlslShaders/Sky/AtmosphereConstants.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace {

using namespace VE::Atmosphere;

// Of the sun as it is seen from the Earth.
constexpr float SunRadius{0.00465f};

// How much of the light a kilometer of air takes away. As FindMedium() of Atmosphere.glsl.
glm::vec3 FindExtinction(const float height, const float haze) {
    const auto rayleigh{glm::vec3{RayleighRed, RayleighGreen, RayleighBlue} * std::exp(-height / RayleighHeight)};
    const auto dust{haze * (MieScattering + MieAbsorption) * std::exp(-height / MieHeight)};
    const auto ozone{glm::vec3{OzoneRed, OzoneGreen, OzoneBlue} * std::max(1.f - std::abs(height - OzoneHeight) / OzoneHalfWidth, 0.f)};
    return rayleigh + dust + ozone;
}

// The part of the disk of the sun that is above the horizon.
float FindVisiblePart(const float sunCosine) {
    return glm::smoothstep(-SunRadius, SunRadius, sunCosine);
}

}

glm::vec3 VE::Atmosphere::FindTransmittance(const float sunCosine, const float haze) {
    // Below the horizon only what is left of the disk shines, through the longest way.
    const auto cosine{std::max(sunCosine, 0.f)};
    constexpr float radius{GroundRadius + ViewerHeight};
    const auto length{-radius * cosine + std::sqrt(radius * radius * (cosine * cosine - 1.f) + TopRadius * TopRadius)};
    constexpr int stepCount{64};
    glm::vec3 depth{0.f};
    for (int i{0}; i < stepCount; ++i) {
        // Short steps first: the air is the densest near the ground.
        const auto begin{static_cast<float>(i) / stepCount};
        const auto end{static_cast<float>(i + 1) / stepCount};
        const auto along{0.5f * (begin * begin + end * end) * length};
        const auto height{std::sqrt(radius * radius + along * along + 2.f * radius * along * cosine) - GroundRadius};
        depth += FindExtinction(height, haze) * (end * end - begin * begin) * length;
    }
    return glm::exp(-depth) * FindVisiblePart(sunCosine);
}
