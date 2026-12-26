// How much of the light of the sun comes through the air, and what the shaders are told of the sky.

#include "Rendering/Atmosphere.h"
#include "Rendering/SceneLights.h"
#include "Rendering/SkyData.h"
#include "Resources/SkySettings.h"
#include "Shaders/GlslShaders/Sky/SkyKinds.h"

#include <glm/glm.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <optional>

namespace {

using VE::Atmosphere::FindTransmittanceToSun;

float CosineAt(const float degrees) {
    return std::sin(glm::radians(degrees));
}

}

TEST(Atmosphere, TheSunIsRedderAndFainterTheLowerItIs) {
    // Of what comes when it is overhead, from the same computation as the ones of SkyTests.cpp.
    const auto overhead{FindTransmittanceToSun(1.f, 1.f)};
    const auto high{FindTransmittanceToSun(CosineAt(60.f), 1.f) / overhead};
    EXPECT_NEAR(high.r, 0.9901f, 0.005f);
    EXPECT_NEAR(high.g, 0.9780f, 0.005f);
    EXPECT_NEAR(high.b, 0.9588f, 0.005f);
    const auto low{FindTransmittanceToSun(CosineAt(10.f), 1.f) / overhead};
    EXPECT_NEAR(low.r, 0.7459f, 0.01f);
    EXPECT_NEAR(low.g, 0.5221f, 0.01f);
    EXPECT_NEAR(low.b, 0.2884f, 0.01f);
}

TEST(Atmosphere, TheSunSetsLittleByLittle) {
    float before{1.f};
    for (const float degrees : {1.f, 0.2f, 0.1f, 0.f, -0.1f, -0.2f}) {
        const auto light{FindTransmittanceToSun(CosineAt(degrees), 1.f).r};
        EXPECT_LT(light, before) << degrees;
        EXPECT_GT(light, 0.f) << degrees;
        before = light;
    }
    EXPECT_EQ(FindTransmittanceToSun(CosineAt(-0.3f), 1.f), glm::vec3{0.f});
    EXPECT_EQ(FindTransmittanceToSun(-1.f, 1.f), glm::vec3{0.f});
}

TEST(Atmosphere, DustTakesLightAway) {
    EXPECT_GT(FindTransmittanceToSun(0.5f, 0.f).g, FindTransmittanceToSun(0.5f, 1.f).g);
    EXPECT_GT(FindTransmittanceToSun(0.5f, 1.f).g, FindTransmittanceToSun(0.5f, 10.f).g);
}

TEST(SkyData, TheSunIsAsBrightAsItsLightWhenItIsOverhead) {
    const glm::vec3 color{1.f, 0.5f, 2.f};
    const auto sky{MakeSkyData({.Kind = SkyKind::Atmosphere, .Haze = 3.f}, VE::Scene::SunLight{.ToSun = {0.f, 1.f, 0.f}, .Color = color})};
    EXPECT_EQ(sky.Kind, VE::SkyKinds::AtmosphereSky);
    const auto onTheGround{sky.SunIrradiance * FindTransmittanceToSun(1.f, 3.f) / std::numbers::pi_v<float>};
    EXPECT_LT(glm::distance(onTheGround, color), 1e-4f);
}

TEST(SkyData, ASkyOfOneColorDoesNotDependOnTheSun) {
    const SkySettings settings{.Kind = SkyKind::Color, .Color = glm::vec3{1.f}, .Haze = 7.f};
    EXPECT_EQ(MakeSkyData(settings, std::nullopt), MakeSkyData(settings, VE::Scene::SunLight{.ToSun = {1.f, 0.f, 0.f}, .Color = glm::vec3{1.f}}));
    EXPECT_NEAR(MakeSkyData(settings, std::nullopt).Color.r, 1.f, 1e-5f);
}

TEST(SkyData, WithoutASunAnAtmosphereHasNoLight) {
    EXPECT_EQ(MakeSkyData({.Kind = SkyKind::Atmosphere}, std::nullopt).SunIrradiance, glm::vec3{0.f});
}
