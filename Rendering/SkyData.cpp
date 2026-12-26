#include "SkyData.h"

#include "Rendering/Atmosphere.h"
#include "Shaders/GlslShaders/Sky/SkyKinds.h"

#include <glm/glm.hpp>
#include <glm/gtc/color_space.hpp>

#include <numbers>

SkyData MakeSkyData(const SkySettings& settings, const std::optional<VE::Scene::SunLight>& sun) {
    if (settings.Kind == SkyKind::Color) {
        return {.Color = glm::convertSRGBToLinear(settings.Color), .Kind = VE::SkyKinds::ColorSky};
    }
    SkyData sky{.Kind = VE::SkyKinds::AtmosphereSky, .Haze = settings.Haze, .GroundAlbedo = glm::convertSRGBToLinear(settings.GroundColor)};
    if (sun) {
        // The sun is as bright as its light says when it is overhead: outside of the air there is more of it.
        sky.SunIrradiance = std::numbers::pi_v<float> * sun->Color / VE::Atmosphere::FindTransmittanceToSun(1.f, settings.Haze);
        sky.ToSun = sun->ToSun;
    }
    return sky;
}

glm::vec3 FindSunTint(const SkySettings& settings, const float sunCosine) {
    if (settings.Kind == SkyKind::Color) {
        return glm::vec3{1.f};
    }
    return VE::Atmosphere::FindTransmittanceToSun(sunCosine, settings.Haze) / VE::Atmosphere::FindTransmittanceToSun(1.f, settings.Haze);
}
