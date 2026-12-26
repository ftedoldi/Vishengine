// Checks what is behind the scene, and the light that comes from it.

#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/Sky.h"
#include "Resources/SkySettings.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/ComputeGroups.h"
#include "Shaders/GlslShaders/Sky/EnvironmentConstants.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TestDrawable.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace {

using VE::Environment::CoefficientCount;
using VE::Environment::MapSize;

class SkyTest : public RenderPipelineTest {
protected:
    void ShowSky() { Registry.get<View>(ViewEntity).Layers.Add(RenderLayer::Sky); }

    std::vector<glm::vec4> ReadCoefficients(const GpuBuffer& buffer) {
        std::vector<glm::vec4> coefficients(CoefficientCount);
        buffer.Read(0, coefficients);
        return coefficients;
    }
};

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
    const auto found{ReadCoefficients(coefficients)};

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
    const auto isMade{[&](const SkySettings& settings) {
        const auto before{Device().GetCommands().GetStatistics().MemoryBarriers};
        sky.Update(settings, *Pipelines);
        return Device().GetCommands().GetStatistics().MemoryBarriers > before;
    }};
    EXPECT_TRUE(isMade({.Color = glm::vec3{0.5f}}));
    EXPECT_FALSE(isMade({.Color = glm::vec3{0.5f}}));
    EXPECT_TRUE(isMade({.Color = glm::vec3{0.6f}}));
}
