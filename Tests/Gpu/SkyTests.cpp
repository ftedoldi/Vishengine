// Checks what is behind the scene, and the light that comes from it.

#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Coordinates/ProjectionUtils.h"
#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/SceneLights.h"
#include "Rendering/Sky.h"
#include "Rendering/SkyData.h"
#include "Resources/SkySettings.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/ComputeGroups.h"
#include "Shaders/GlslShaders/Sky/AtmosphereConstants.h"
#include "Shaders/GlslShaders/Sky/EnvironmentConstants.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TestDrawable.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <span>
#include <vector>

namespace {

using VE::Environment::CoefficientCount;
using VE::Environment::MapSize;

// The block PushConstants of ReadDirections.comp.
struct LevelConstants {
    int32_t Level{};
};

class SkyTest : public RenderPipelineTest {
protected:
    void ShowSky() { Registry.get<View>(ViewEntity).Layers.Add(RenderLayer::Sky); }

    // The light that comes from some directions.
    static std::vector<glm::vec4> ReadSky(const Sky& sky, const std::span<const glm::vec3> directions) {
        std::vector<glm::vec4> values{};
        for (const auto& direction : directions) {
            values.emplace_back(direction, 0.f);
        }
        GpuBuffer buffer{Device(), GpuBufferUsage::Storage};
        buffer.SetData(values);
        auto read{GpuPipeline::Compute(Device(), ShaderFile("ReadDirections.comp.spv"))};
        auto& commands{Device().GetCommands()};
        commands.Use(read);
        commands.SetPushConstants(LevelConstants{});
        commands.BindTexture(VE::Bindings::EnvironmentMapBinding, sky.GetEnvironmentMap(), Device().GetSampler({}));
        commands.BindStorageBuffer(0, buffer);
        commands.Dispatch(static_cast<uint32_t>(values.size()));
        buffer.Read(0, values);
        return values;
    }
};

// The height above the horizon and how far around from +X, in degrees.
glm::vec3 DirectionAt(const float height, const float around) {
    const float up{glm::radians(height)};
    const float turn{glm::radians(around)};
    return {std::cos(up) * std::cos(turn), std::sin(up), std::cos(up) * std::sin(turn)};
}

// Of a white sun, as bright as white when it is overhead.
SkyData AtmosphereWithSun(const glm::vec3 toSun) {
    auto sky{MakeSkyData({.Kind = SkyKind::Atmosphere}, VE::Scene::SunLight{.ToSun = toSun, .Color = glm::vec3{1.f}})};
    sky.GroundAlbedo = glm::vec3{0.3f};
    return sky;
}

// As FindIrradiance() of Irradiance.glsl.
glm::vec3 FindIrradiance(const std::vector<glm::vec4>& c, const glm::vec3 n) {
    return glm::vec3{c[0] + c[1] * n.y + c[2] * n.z + c[3] * n.x + c[4] * n.x * n.y + c[5] * n.y * n.z + c[6] * (3.f * n.z * n.z - 1.f) + c[7] * n.x * n.z +
                     c[8] * (n.x * n.x - n.y * n.y)};
}

// As WriteEnvironment.comp.
glm::vec3 LightFrom(const glm::vec3 direction) {
    const float glow{std::pow(std::max(glm::dot(direction, glm::normalize(glm::vec3{1.f, 1.f, -2.f})), 0.f), 6.f)};
    return {std::max(direction.y, 0.f), 0.5f + 0.5f * direction.x, 4.f * glow};
}

// Directions that are spread evenly.
std::vector<glm::vec3> SpreadDirections(const int count) {
    std::vector<glm::vec3> directions{};
    for (int i{0}; i < count; ++i) {
        const float y{1.f - (2.f * static_cast<float>(i) + 1.f) / static_cast<float>(count)};
        const float turn{std::numbers::pi_v<float> * (1.f + std::sqrt(5.f)) * static_cast<float>(i)};
        const float radius{std::sqrt(1.f - y * y)};
        directions.emplace_back(radius * std::cos(turn), y, radius * std::sin(turn));
    }
    return directions;
}

}

// ---------------------------------------------------------------------------------------------------------------------
// What is seen
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(SkyTest, ItIsSeenWhereNothingElseIs) {
    SetSky({0.2f, 0.4f, 0.8f});
    ShowSky();
    AddQuad(White, {0.f, 0.f, -4.f});
    const auto image{Render()};
    const Pixel sky{51, 102, 204, 255};
    // The quad covers a quarter of each side, in the middle.
    EXPECT_EQ(image.Count([&](const Pixel& pixel) { return pixel == sky; }), image.Width * image.Height) << "it lights the white quad with its own color";

    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{1.f});
    const auto lit{Render()};
    EXPECT_EQ(lit.Center(), (Pixel{255, 255, 255, 255}));
    EXPECT_EQ(lit.At(4, 4), sky);
    EXPECT_EQ(lit.Count([&](const Pixel& pixel) { return pixel == sky; }), image.Width * image.Height * 15 / 16);
}

TEST_F(SkyTest, ItIsSeenBehindTheGlass) {
    SetSky(glm::vec3{1.f});
    ShowSky();
    AddInstance({MakeQuadMesh(White).Mesh, {Assets->Materials.Add({.ColorDiffuse = {0.f, 1.f, 0.f, 0.25f}, .IsBlended = true})}}, Transform{{0.f, 0.f, -2.f}});
    const auto pixel{Render().Center()};
    EXPECT_NEAR(pixel.R, PixelOf(0.75f), 2);
    EXPECT_EQ(pixel.G, 255);
}

TEST_F(SkyTest, AViewWithoutItsLayerHasAPlainBackground) {
    SetSky(glm::vec3{1.f});
    AddQuad(Green, {0.f, 0.f, -4.f});
    const auto image{Render()};
    EXPECT_EQ(image.Center(), (Pixel{0, 255, 0, 255})) << "lit all the same";
    EXPECT_TRUE(IsBackground(image.At(4, 4)));
}

TEST_F(SkyTest, WithoutSettingsItIsBlackAndGivesNoLight) {
    ShowSky();
    AddQuad(White, {0.f, 0.f, -4.f});
    const auto image{Render()};
    EXPECT_EQ(image.Center(), (Pixel{0, 0, 0, 255}));
    EXPECT_EQ(image.At(4, 4), (Pixel{0, 0, 0, 255}));
}

// ---------------------------------------------------------------------------------------------------------------------
// The light that it gives
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(SkyTest, OneColorLightsEverySideTheSame) {
    SetSky({0.2f, 0.4f, 0.8f});
    const TestDrawable quad{MakeQuadMesh(White).Mesh, {Assets->Materials.Add({.ColorDiffuse = White, .IsTwoSided = true})}};
    // Out of sight: the mesh goes with the last one that has it.
    AddInstance(quad, Transform{{0.f, 0.f, 50.f}});
    for (const auto& axis : SpreadDirections(12)) {
        const auto entity{AddInstance(quad, Transform{{0.f, 0.f, -2.f}, glm::angleAxis(1.f, axis)})};
        EXPECT_EQ(Render().Center(), (Pixel{51, 102, 204, 255}));
        Registry.destroy(entity);
    }
}

TEST_F(SkyTest, TheCoefficientsGiveTheLightThatASurfaceTakesFromAllAround) {
    const GpuImage map{Device(), {.Width = MapSize, .Height = MapSize, .Format = GpuFormat::RGBA16Float, .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage, .IsCube = true}};
    const GpuBuffer coefficients{Device(), GpuBufferUsage::Storage, CoefficientCount * sizeof(glm::vec4)};
    auto write{GpuPipeline::Compute(Device(), ShaderFile("WriteEnvironment.comp.spv"))};
    auto& commands{Device().GetCommands()};
    commands.Use(write);
    commands.BindStorageImage(VE::Bindings::EnvironmentMapLevelBinding, map);
    commands.Dispatch(MapSize / VE::Compute::ImageGroupSize, MapSize / VE::Compute::ImageGroupSize, 6);
    commands.Use(Pipelines->ProjectIrradiance);
    commands.BindTexture(VE::Bindings::EnvironmentMapBinding, map, Device().GetSampler({}));
    commands.BindStorageBuffer(VE::Bindings::IrradianceCoefficientBinding, coefficients);
    commands.Dispatch(1);
    std::vector<glm::vec4> found(CoefficientCount);
    coefficients.Read(0, found);

    const auto directions{SpreadDirections(20000)};
    for (const auto& normal : SpreadDirections(60)) {
        glm::vec3 sum{0.f};
        for (const auto& direction : directions) {
            sum += std::max(glm::dot(normal, direction), 0.f) * LightFrom(direction);
        }
        // Each direction is a part of the 4 pi of the sphere, and a white surface sends the irradiance divided by pi.
        const auto expected{4.f * sum / static_cast<float>(directions.size())};
        const auto irradiance{FindIrradiance(found, normal)};
        for (int channel{0}; channel < 3; ++channel) {
            // Of a light that is up to 4: nine numbers do not follow it exactly.
            EXPECT_NEAR(irradiance[channel], expected[channel], 0.03f) << "channel " << channel << ", normal " << normal.x << " " << normal.y << " " << normal.z;
        }
    }
}

TEST_F(SkyTest, NothingIsMadeAgainWhenNothingChanges) {
    Sky sky{Device()};
    // Each dispatch waits for what was written before it.
    const auto isMade{[&](const SkyData& data) {
        const auto before{Device().GetCommands().GetStatistics().MemoryBarriers};
        sky.Update(data, *Pipelines);
        return Device().GetCommands().GetStatistics().MemoryBarriers > before;
    }};
    const VE::Scene::SunLight high{.ToSun = {0.f, 1.f, 0.f}, .Color = glm::vec3{1.f}};
    const VE::Scene::SunLight low{.ToSun = {1.f, 0.f, 0.f}, .Color = glm::vec3{1.f}};
    const SkySettings gray{.Kind = SkyKind::Color, .Color = glm::vec3{0.5f}};
    EXPECT_TRUE(isMade(MakeSkyData(gray, high)));
    EXPECT_FALSE(isMade(MakeSkyData(gray, low))) << "a sky of one color has no sun";
    EXPECT_TRUE(isMade(MakeSkyData({.Kind = SkyKind::Atmosphere}, high)));
    EXPECT_FALSE(isMade(MakeSkyData({.Kind = SkyKind::Atmosphere}, high)));
    EXPECT_TRUE(isMade(MakeSkyData({.Kind = SkyKind::Atmosphere}, low)));
}

// ---------------------------------------------------------------------------------------------------------------------
// The atmosphere
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(SkyTest, TheAtmosphereAgreesWithAComputationWithoutTables) {
    // The same model, added up on the CPU with more and shorter steps and without tables: straight up, 20 degrees high away from the sun and
    // at its side, near the horizon, towards the sun and above it, and down at the ground.
    const std::array directions{DirectionAt(90.f, 0.f), DirectionAt(20.f, 180.f), DirectionAt(20.f, 90.f), DirectionAt(5.f, 120.f), DirectionAt(45.f, 40.f), DirectionAt(-40.f, 30.f)};
    struct Expected {
        float SunHeight{};
        std::array<glm::vec3, 6> Light{};
    };
    const std::array suns{
        Expected{60.f, {{{0.0255f, 0.0565f, 0.1451f}, {0.0445f, 0.1011f, 0.2445f}, {0.0461f, 0.1044f, 0.2511f}, {0.1262f, 0.2390f, 0.4075f}, {0.0369f, 0.0796f, 0.1970f}, {0.2569f, 0.2538f, 0.2489f}}}},
        Expected{10.f, {{{0.0098f, 0.0200f, 0.0483f}, {0.0410f, 0.0765f, 0.1475f}, {0.0261f, 0.0501f, 0.1035f}, {0.0841f, 0.1283f, 0.1599f}, {0.0185f, 0.0358f, 0.0795f}, {0.0388f, 0.0272f, 0.0151f}}}},
        Expected{0.f, {{{0.0041f, 0.0043f, 0.0084f}, {0.0185f, 0.0158f, 0.0214f}, {0.0109f, 0.0104f, 0.0162f}, {0.0308f, 0.0179f, 0.0124f}, {0.0073f, 0.0074f, 0.0133f}, {0.f, 0.f, 0.f}}}}};
    Sky sky{Device()};
    for (const auto& [sunHeight, light] : suns) {
        sky.Update(AtmosphereWithSun(DirectionAt(sunHeight, 0.f)), *Pipelines);
        const auto found{ReadSky(sky, directions)};
        for (std::size_t i{0}; i < directions.size(); ++i) {
            for (int channel{0}; channel < 3; ++channel) {
                EXPECT_NEAR(found[i][channel], light[i][channel], 0.05f * light[i][channel] + 0.0005f) << "sun at " << sunHeight << ", direction " << i << ", channel " << channel;
            }
        }
    }
}

TEST_F(SkyTest, TheSkyTurnsWithTheSun) {
    Sky sky{Device()};
    const auto readAround{[&](const float around) {
        sky.Update(AtmosphereWithSun(DirectionAt(15.f, around)), *Pipelines);
        return ReadSky(sky, std::array{DirectionAt(20.f, around + 30.f), DirectionAt(20.f, around - 30.f), DirectionAt(10.f, around + 170.f)});
    }};
    const auto first{readAround(0.f)};
    for (const float around : {50.f, 135.f, 270.f}) {
        const auto turned{readAround(around)};
        for (std::size_t i{0}; i < first.size(); ++i) {
            EXPECT_LT(glm::distance(turned[i], first[i]), 0.01f * glm::length(first[i])) << around << " " << i;
        }
    }
}

TEST_F(SkyTest, WithoutASunAnAtmosphereIsDark) {
    Registry.ctx().insert_or_assign(SkySettings{.Kind = SkyKind::Atmosphere});
    ShowSky();
    AddQuad(White, {0.f, 0.f, -4.f});
    EXPECT_EQ(Render().Count([](const Pixel& pixel) { return pixel == Pixel{0, 0, 0, 255}; }), ViewSize * ViewSize);
}

TEST_F(SkyTest, TheLightThatCastsTheShadowsIsTheSun) {
    Registry.ctx().insert_or_assign(SkySettings{.Kind = SkyKind::Atmosphere});
    ShowSky();
    const auto sun{AddDirectionalLight({0.f, -1.f, 0.f}, glm::vec3{1.f})};
    AddShadows(sun);
    const auto noon{Render()};
    const auto blue{noon.At(ViewSize / 2, ViewSize - 5)};
    EXPECT_GT(blue.B, blue.G + 20);
    EXPECT_GT(blue.G, blue.R + 20);
    Point(sun, {0.f, -0.05f, 1.f});
    const auto evening{Render()};
    const auto red{evening.At(ViewSize / 2, ViewSize / 2 + 6)};
    EXPECT_GT(red.R, red.B) << "towards the sun that sets";
    EXPECT_LT(evening.At(ViewSize / 2, ViewSize - 5).B, blue.B);
}

TEST_F(SkyTest, TheDiskOfTheSunIsWhereItIsAndAsLargeAsItIs) {
    Registry.ctx().insert_or_assign(SkySettings{.Kind = SkyKind::Atmosphere});
    ShowSky();
    const auto sun{AddDirectionalLight({0.f, 0.f, 1.f}, glm::vec3{1.f})};
    AddShadows(sun);
    // The camera looks along -Z: 5 degrees are 64 pixels.
    const Transform up{{}, glm::angleAxis(glm::radians(30.f), glm::vec3{1.f, 0.f, 0.f})};
    Registry.get<RelativeTransform>(CameraEntity).Value = up;
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    Registry.replace<Projection>(CameraEntity, ProjectionUtils::MakePerspective(glm::radians(5.f), 1.f, 0.1f, 100.f));
    Point(sun, up.Rotation * glm::vec3{0.f, 0.f, 1.f});
    const auto isDisk{[](const Pixel& pixel) { return pixel == Pixel{255, 255, 255, 255}; }};
    const auto image{Render()};
    EXPECT_TRUE(isDisk(image.Center()));
    // A disk of 0.53 degrees.
    const auto radius{glm::degrees(VE::Atmosphere::SunRadius) * static_cast<float>(ViewSize) / 5.f};
    EXPECT_NEAR(image.Count(isDisk), std::numbers::pi_v<float> * radius * radius, 12.f);
    EXPECT_FALSE(isDisk(image.At(ViewSize / 2 + 8, ViewSize / 2)));
    // It leaves nothing behind for what is drawn after it: the back of a quad is still not drawn.
    const auto back{AddInstance(MakeQuadMesh(Red), Transform{up.Rotation * glm::vec3{0.f, 0.f, -50.f}, up.Rotation * glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f})})};
    Render();
    EXPECT_EQ(Render().Count(isDisk), image.Count(isDisk));
    Registry.destroy(back);

    // It is behind everything.
    const auto quad{AddInstance(MakeQuadMesh(Red), Transform{up.Rotation * glm::vec3{0.f, 0.f, -50.f}, up.Rotation})};
    EXPECT_EQ(Render().Count(isDisk), 0);
    Registry.destroy(quad);
    // Below the horizon there is none.
    Registry.get<RelativeTransform>(CameraEntity).Value.Rotation = glm::quat{0.f, 0.f, 0.f, 1.f};
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    Point(sun, {0.f, std::sin(glm::radians(1.f)), std::cos(glm::radians(1.f))});
    EXPECT_EQ(Render().Count(isDisk), 0);
}

TEST_F(SkyTest, AnOrthographicCameraSeesOneColorAndNoSun) {
    Registry.ctx().insert_or_assign(SkySettings{.Kind = SkyKind::Atmosphere});
    ShowSky();
    const auto sun{AddDirectionalLight({0.f, -0.5f, 1.f}, glm::vec3{1.f})};
    AddShadows(sun);
    Registry.replace<Projection>(CameraEntity, ProjectionUtils::MakeOrthographic(-1.f, 1.f, -1.f, 1.f, 0.1f, 100.f));
    const auto image{Render()};
    // But for the noise of a step.
    EXPECT_EQ(image.Count([&](const Pixel& pixel) { return std::abs(pixel.R - image.Center().R) <= 1 && std::abs(pixel.B - image.Center().B) <= 1; }), ViewSize * ViewSize);
    EXPECT_GT(image.Center().B, 0);
}
