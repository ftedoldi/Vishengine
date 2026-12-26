#include "SceneLights.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Transforms/WorldTransform.h"
#include "Rendering/SkyData.h"
#include "Resources/SkySettings.h"

#include <glm/glm.hpp>
#include <glm/gtc/color_space.hpp>

#include <algorithm>
#include <cmath>

namespace {

using VE::Scene::PointLightData;

// What the shaders add up: the color of a light is as a display shows it.
glm::vec3 ToLight(const glm::vec3 color, const float intensity) {
    return glm::convertSRGBToLinear(color) * intensity;
}

// Where a light with the rotation of its entity shines, as the view sees it: along its -Z.
glm::vec3 FindDirection(const Transform& viewTransform, const Transform& light) {
    return viewTransform.Rotation * (light.Rotation * glm::vec3{0.f, 0.f, -1.f});
}

// Of length 1, in the world.
glm::vec3 FindToSun(const Transform& light) {
    return glm::normalize(light.Rotation * glm::vec3{0.f, 0.f, 1.f});
}

void LimitToCone(PointLightData& light, const LightCone& cone, const glm::vec3 direction) {
    const auto innerCosine{std::cos(glm::radians(cone.InnerAngle))};
    light.Direction = direction;
    light.ConeCosine = std::cos(glm::radians(cone.OuterAngle));
    // The two angles can be nearly the same: the border is sharp then.
    light.ConeSharpness = 1.f / std::max(innerCosine - light.ConeCosine, 1e-4f);
}

}

std::optional<VE::Scene::SunLight> VE::Scene::FindSun(const entt::registry& registry) {
    const auto cascades{registry.view<const ShadowCascade>()};
    if (cascades.empty()) {
        return std::nullopt;
    }
    // They are all of the same light.
    const auto entity{cascades.get<const ShadowCascade>(cascades.front()).Light};
    if (!registry.valid(entity) || !registry.all_of<DirectionalLight, WorldTransform>(entity)) {
        return std::nullopt;
    }
    const auto& light{registry.get<const DirectionalLight>(entity)};
    return SunLight{.ToSun = FindToSun(registry.get<const WorldTransform>(entity).Value),
                    .Color = ToLight(light.Diffuse, light.Intensity)};
}

VE::Scene::LightsData VE::Scene::FindLights(const entt::registry& registry, const Transform& viewTransform, const CastShadows& shadows) {
    LightsData lights{.ShadowMatrices = shadows.Matrices, .ShadowTexelSizes = shadows.TexelSizes};
    std::size_t pointCount{0};
    for (const auto [entity, light, worldTransform] : registry.view<const PointLight, const WorldTransform>().each()) {
        if (pointCount == MaxPointLights) {
            break;
        }
        auto& pointLight{lights.PointLights[pointCount++]};
        pointLight = {.Position = viewTransform.TransformPosition(worldTransform.Value.Position), .Constant = light.Constant,
                      .Diffuse = ToLight(light.Diffuse, light.Intensity), .Linear = light.Linear,
                      .Specular = ToLight(light.Specular, light.Intensity), .Quadratic = light.Quadratic};
        if (const auto* const cone{registry.try_get<const LightCone>(entity)}) {
            LimitToCone(pointLight, *cone, FindDirection(viewTransform, worldTransform.Value));
        }
    }
    const auto directionalLights{registry.view<const DirectionalLight, const WorldTransform>()};
    std::size_t directionalCount{0};
    const auto addDirectional{[&](const entt::entity entity) {
        const auto [light, worldTransform]{directionalLights.get(entity)};
        lights.DirectionalLights[directionalCount++] = {.Direction = FindDirection(viewTransform, worldTransform.Value),
                                                        .Diffuse = ToLight(light.Diffuse, light.Intensity),
                                                        .Specular = ToLight(light.Specular, light.Intensity)};
    }};
    // The one that casts the shadows first: when they are too many, it is not one of those that are left out.
    if (directionalLights.contains(shadows.Light)) {
        lights.ShadowLightIndex = 0;
        addDirectional(shadows.Light);
        // It is the sun.
        if (const auto* const sky{registry.ctx().find<const SkySettings>()}) {
            const auto& worldTransform{directionalLights.get<const WorldTransform>(shadows.Light)};
            const auto tint{FindSunTint(*sky, FindToSun(worldTransform.Value).y)};
            lights.DirectionalLights[0].Diffuse *= tint;
            lights.DirectionalLights[0].Specular *= tint;
        }
    }
    for (const auto entity : directionalLights) {
        if (directionalCount == MaxDirectionalLights) {
            break;
        }
        if (entity != shadows.Light) {
            addDirectional(entity);
        }
    }
    lights.PointLightCount = static_cast<int32_t>(pointCount);
    lights.DirectionalLightCount = static_cast<int32_t>(directionalCount);
    return lights;
}
