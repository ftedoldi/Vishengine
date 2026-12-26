// What the shaders are told of the lights of a scene.

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Rendering/SceneLights.h"
#include "Resources/SkySettings.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Support/GlmTesting.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

using VE::Scene::FindLights;
using VE::Scene::MaxDirectionalLights;
using VE::Scene::MaxPointLights;

namespace {

class SceneLightsTest : public testing::Test {
protected:
    entt::entity AddSun(const float red) {
        const auto entity{Registry.create()};
        Registry.emplace<DirectionalLight>(entity).Diffuse = {red, 0.f, 0.f};
        Registry.emplace<WorldTransform>(entity);
        return entity;
    }

    entt::entity AddLamp(const glm::vec3 position) {
        const auto entity{Registry.create()};
        Registry.emplace<PointLight>(entity).Diffuse = glm::vec3{1.f};
        Registry.emplace<WorldTransform>(entity).Value.Position = position;
        return entity;
    }

    entt::registry Registry{};
};

}

TEST_F(SceneLightsTest, WithoutLightsThereAreNone) {
    const auto lights{FindLights(Registry, Transform{}, {})};
    EXPECT_EQ(lights.DirectionalLightCount, 0);
    EXPECT_EQ(lights.PointLightCount, 0);
    EXPECT_EQ(lights.ShadowLightIndex, -1);
}

TEST_F(SceneLightsTest, TheOneWithTheShadowsIsNeverLeftOut) {
    const auto first{AddSun(1.f)};
    for (uint32_t i{0}; i < 2 * MaxDirectionalLights; ++i) {
        AddSun(0.f);
    }
    const auto lights{FindLights(Registry, Transform{}, {.Light = first})};
    ASSERT_EQ(lights.DirectionalLightCount, static_cast<int32_t>(MaxDirectionalLights));
    ASSERT_GE(lights.ShadowLightIndex, 0);
    EXPECT_NEAR(lights.DirectionalLights[static_cast<std::size_t>(lights.ShadowLightIndex)].Diffuse.r, 1.f, 1e-5f);
}

TEST_F(SceneLightsTest, EachLightIsThereOnce) {
    AddSun(0.f);
    const auto second{AddSun(1.f)};
    AddSun(0.f);
    const auto lights{FindLights(Registry, Transform{}, {.Light = second})};
    EXPECT_EQ(lights.DirectionalLightCount, 3);
    EXPECT_EQ(std::ranges::count_if(lights.DirectionalLights, [](const auto& light) { return light.Diffuse.r > 0.f; }), 1);
}

TEST_F(SceneLightsTest, WithoutShadowsNoLightCastsThem) {
    AddSun(1.f);
    EXPECT_EQ(FindLights(Registry, Transform{}, {}).ShadowLightIndex, -1);
}

TEST_F(SceneLightsTest, ALightThatIsGoneCastsNoShadows) {
    const auto gone{AddSun(1.f)};
    Registry.destroy(gone);
    AddSun(1.f);
    const auto lights{FindLights(Registry, Transform{}, {.Light = gone})};
    EXPECT_EQ(lights.DirectionalLightCount, 1);
    EXPECT_EQ(lights.ShadowLightIndex, -1);
}

TEST_F(SceneLightsTest, TheyAreInTheSpaceOfTheView) {
    AddSun(1.f);
    AddLamp({5.f, 0.f, 0.f});
    // Looks along +X from 2 meters on it: what is there is in front, along its -Z.
    const Transform camera{glm::vec3{2.f, 0.f, 0.f}, glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 1.f, 0.f})};
    const auto lights{FindLights(Registry, camera.InvertWithoutScale(), {})};
    EXPECT_VEC3_NEAR(lights.PointLights[0].Position, glm::vec3(0.f, 0.f, -3.f), 1e-5f);
    // The sun shines along the -Z of the world, which is on the left of the camera.
    EXPECT_VEC3_NEAR(lights.DirectionalLights[0].Direction, glm::vec3(-1.f, 0.f, 0.f), 1e-5f);
}

TEST_F(SceneLightsTest, TheColorsAreLinearAndTimesTheIntensity) {
    Registry.get<PointLight>(AddLamp({})).Intensity = 10.f;
    auto& gray{Registry.get<DirectionalLight>(AddSun(0.5f))};
    gray.Intensity = 2.f;
    const auto lights{FindLights(Registry, Transform{}, {})};
    EXPECT_VEC3_NEAR(lights.PointLights[0].Diffuse, glm::vec3{10.f}, 1e-4f);
    // Half of white, as a display shows it, is 21% of its light.
    EXPECT_NEAR(lights.DirectionalLights[0].Diffuse.r, 2.f * 0.214f, 1e-3f);
}

TEST_F(SceneLightsTest, TheSunIsRedderAndFainterWhenItIsLow) {
    const auto sun{AddSun(0.f)};
    Registry.get<DirectionalLight>(sun).Diffuse = glm::vec3{1.f};
    const auto shine{[&](const float height, const entt::entity shadows) {
        // It shines along its -Z.
        Registry.get<WorldTransform>(sun).Value.Rotation = glm::angleAxis(glm::radians(-height), glm::vec3{1.f, 0.f, 0.f});
        return FindLights(Registry, Transform{}, {.Light = shadows}).DirectionalLights[0].Diffuse;
    }};
    Registry.ctx().emplace<SkySettings>(SkySettings{.Kind = SkyKind::Atmosphere});
    EXPECT_VEC3_NEAR(shine(90.f, sun), glm::vec3{1.f}, 1e-4f);
    const auto low{shine(5.f, sun)};
    EXPECT_LT(low.r, 0.8f);
    EXPECT_LT(low.b, 0.3f * low.r);
    EXPECT_VEC3_NEAR(shine(-5.f, sun), glm::vec3{0.f}, 1e-6f);
    EXPECT_VEC3_NEAR(shine(5.f, entt::null), glm::vec3{1.f}, 1e-4f) << "another light is not the sun";
    Registry.ctx().get<SkySettings>().Kind = SkyKind::Color;
    EXPECT_VEC3_NEAR(shine(5.f, sun), glm::vec3{1.f}, 1e-4f) << "there is no air";
}

TEST_F(SceneLightsTest, TheSunOfTheSkyIsTheLightWithTheShadows) {
    EXPECT_FALSE(VE::Scene::FindSun(Registry));
    AddSun(1.f);
    EXPECT_FALSE(VE::Scene::FindSun(Registry)) << "none has shadow maps";
    const auto entity{AddSun(0.5f)};
    Registry.get<DirectionalLight>(entity).Intensity = 2.f;
    Registry.get<WorldTransform>(entity).Value.Rotation = glm::angleAxis(glm::radians(-90.f), glm::vec3{1.f, 0.f, 0.f});
    Registry.emplace<ShadowCascade>(Registry.create(), ShadowCascade{.Light = entity});
    const auto sun{VE::Scene::FindSun(Registry)};
    ASSERT_TRUE(sun);
    EXPECT_VEC3_NEAR(sun->ToSun, glm::vec3(0.f, 1.f, 0.f), 1e-5f);
    EXPECT_NEAR(sun->Color.r, 2.f * 0.214f, 1e-3f);
    Registry.destroy(entity);
    EXPECT_FALSE(VE::Scene::FindSun(Registry)) << "it is gone, and its maps go at the next frame";
}

TEST_F(SceneLightsTest, OnlyALightWithAConeHasOne) {
    AddLamp({});
    const auto everywhere{FindLights(Registry, Transform{}, {}).PointLights[0]};
    EXPECT_EQ(everywhere.ConeCosine, -1.f);
    EXPECT_EQ(everywhere.ConeSharpness, 1.f);

    Registry.clear();
    Registry.emplace<LightCone>(AddLamp({}), LightCone{.InnerAngle = 30.f, .OuterAngle = 60.f});
    const auto spot{FindLights(Registry, Transform{}, {}).PointLights[0]};
    EXPECT_NEAR(spot.ConeCosine, 0.5f, 1e-5f);
    EXPECT_NEAR(spot.ConeSharpness, 1.f / (std::cos(glm::radians(30.f)) - 0.5f), 1e-4f);
    EXPECT_VEC3_NEAR(spot.Direction, glm::vec3(0.f, 0.f, -1.f), 1e-5f);
}

TEST_F(SceneLightsTest, AConeWithASharpBorderIsStillANumber) {
    Registry.emplace<LightCone>(AddLamp({}), LightCone{.InnerAngle = 30.f, .OuterAngle = 30.f});
    EXPECT_TRUE(std::isfinite(FindLights(Registry, Transform{}, {}).PointLights[0].ConeSharpness));
}

TEST_F(SceneLightsTest, TooManyPointLightsAreLeftOut) {
    for (uint32_t i{0}; i < MaxPointLights + 3; ++i) {
        AddLamp({});
    }
    EXPECT_EQ(FindLights(Registry, Transform{}, {}).PointLightCount, static_cast<int32_t>(MaxPointLights));
}
