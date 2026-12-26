// Renders small scenes and checks how they are lit, and what is shown of the light.

#include "AssetStores/MaterialAsset.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Resources/ImageSettings.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

// ---------------------------------------------------------------------------------------------------------------------
// Lights
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RenderPipelineTest, WithoutLightsMeshesAreBlack) {
    AddQuad(White, {0.f, 0.f, -2.f});
    EXPECT_EQ(Render().Center(), (Pixel{0, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, DirectionalLightDependsOnTheAngle) {
    AddQuad(White, {0.f, 0.f, -2.f});
    const auto light{AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f})};
    EXPECT_NEAR(Render().Center().R, 255, 2) << "perpendicular";

    Point(light, {1.f, 0.f, -1.f});
    EXPECT_NEAR(Render().Center().R, PixelOf(std::numbers::sqrt2_v<float> / 2.f), 2) << "at 45 degrees";

    Point(light, {0.f, 0.f, 1.f});
    EXPECT_EQ(Render().Center().R, 0) << "from behind";
}

TEST_F(RenderPipelineTest, DirectionalLightDoesNotDependOnTheCamera) {
    AddQuad(White, {0.f, 0.f, -2.f});
    AddDirectionalLight({1.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
    // The camera moves around the quad, but keeps looking at it.
    auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
    camera.Position = {1.f, 0.f, -1.f};
    camera.Rotation = glm::quatLookAt(glm::normalize(glm::vec3{-1.f, 0.f, -1.f}), glm::vec3{0.f, 1.f, 0.f});
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    EXPECT_NEAR(Render().Center().R, PixelOf(std::numbers::sqrt2_v<float> / 2.f), 2);
}

TEST_F(RenderPipelineTest, AmbientLightIsAddedToTheDiffuseLight) {
    AddQuad(White, {0.f, 0.f, -2.f});
    AddDirectionalLight({0.f, 0.f, -1.f}, {0.2f, 0.f, 0.f}, {0.2f, 0.4f, 0.f});
    const auto pixel{Render().Center()};
    EXPECT_NEAR(pixel.R, PixelOf(2.f * LightOf(0.2f)), 2);
    EXPECT_NEAR(pixel.G, 102, 2);
    EXPECT_EQ(pixel.B, 0);
}

TEST_F(RenderPipelineTest, SeveralDirectionalLightsAreAdded) {
    AddQuad(White, {0.f, 0.f, -2.f});
    AddDirectionalLight({0.f, 0.f, -1.f}, {0.f, 0.f, 0.f}, {1.f, 0.f, 0.f});
    AddDirectionalLight({0.f, 0.f, -1.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f});
    EXPECT_EQ(Render().Center(), (Pixel{255, 255, 0, 255}));
}

TEST_F(RenderPipelineTest, MoreLightsThanTheShaderSupportsAreAccepted) {
    AddQuad(White, {0.f, 0.f, -2.f});
    for (int i{0}; i < 10; ++i) {
        AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.05f}, glm::vec3{0.f});
    }
    for (int i{0}; i < 40; ++i) {
        AddPointLight({0.f, 0.f, 50.f}, glm::vec3{0.f});
    }
    // Only the first 4 directional lights are used.
    EXPECT_NEAR(Render().Center().R, PixelOf(4.f * LightOf(0.05f)), 2);
}

TEST_F(RenderPipelineTest, PointLightFadesWithTheDistance) {
    AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    AddPointLight({0.f, 0.f, -8.f});
    const auto image{Render()};
    // Attenuation at distance 2: 1 / (1 + 0.09 * 2 + 0.032 * 4).
    EXPECT_NEAR(image.Center().R, PixelOf(1.f / 1.308f), 4);
    EXPECT_LT(image.At(5, 32).R, image.Center().R / 2);
}

TEST_F(RenderPipelineTest, PointLightFollowsTheCameraView) {
    AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    AddPointLight({5.f, 0.f, -8.f});
    auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
    camera.Position = {5.f, 0.f, 0.f};
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    EXPECT_NEAR(Render().Center().R, PixelOf(1.f / 1.308f), 4);
}

TEST_F(RenderPipelineTest, PointLightAttenuationCanBeConfigured) {
    AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    auto& light{Registry.get<PointLight>(AddPointLight({0.f, 0.f, -8.f}))};
    light.Constant = 4.f;
    light.Linear = 0.f;
    light.Quadratic = 0.f;
    EXPECT_NEAR(Render().Center().R, PixelOf(1.f / 4.f), 2);
}

TEST_F(RenderPipelineTest, SpecularHighlights) {
    const auto mesh{MakeQuadMesh(glm::vec4{0.f, 0.f, 0.f, 1.f})};
    MaterialAsset material{};
    material.ColorDiffuse = glm::vec4{0.f, 0.f, 0.f, 1.f};
    material.ColorSpecular = glm::vec3{1.f};
    Assets->Materials.Update(mesh.Material.Value, material);
    AddInstance(mesh, Transform{{0.f, 0.f, -10.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 10.f});
    const auto light{AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f})};
    Registry.get<DirectionalLight>(light).Specular = glm::vec3{1.f};
    const auto image{Render()};
    EXPECT_GT(image.Center().R, 240) << "the light is reflected straight into the camera";
    EXPECT_LT(image.At(5, 5).R, 10);
}

// ---------------------------------------------------------------------------------------------------------------------
// From the light to the image
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RenderPipelineTest, ASpotLightShinesOnlyInItsCone) {
    AddQuad(White, {0.f, 0.f, -4.f}, 4.f);
    // From the camera, along its view: at 45 degrees from the middle there is the border of the image.
    const auto light{AddPointLight(glm::vec3{0.f})};
    Registry.get<PointLight>(light) = {.Diffuse = glm::vec3{1.f}, .Constant = 1.f, .Linear = 0.f, .Quadratic = 0.f};
    const auto everywhere{Render()};
    Registry.emplace<LightCone>(light, LightCone{.InnerAngle = 20.f, .OuterAngle = 30.f});
    const auto image{Render()};
    // The pixel that is seen at this angle from the middle, to the right.
    const auto at{[](const float degrees) { return static_cast<int>(static_cast<float>(ViewSize) * 0.5f * (1.f + std::tan(glm::radians(degrees)))); }};
    EXPECT_EQ(image.Center(), everywhere.Center());
    EXPECT_EQ(image.At(at(15.f), ViewSize / 2), everywhere.At(at(15.f), ViewSize / 2));
    const auto border{image.At(at(25.f), ViewSize / 2).R};
    EXPECT_GT(border, 20);
    EXPECT_LT(border, everywhere.At(at(25.f), ViewSize / 2).R - 20) << "it fades";
    EXPECT_EQ(image.At(at(35.f), ViewSize / 2).R, 0);
    EXPECT_EQ(image.At(ViewSize / 2, at(35.f)).R, 0);

    // Turned to the right: along the -Z of its entity.
    Registry.patch<WorldTransform>(light, [](WorldTransform& transform) { transform.Value.Rotation = glm::angleAxis(glm::radians(-35.f), glm::vec3{0.f, 1.f, 0.f}); });
    const auto turned{Render()};
    EXPECT_GT(turned.At(at(35.f), ViewSize / 2).R, 100);
    EXPECT_EQ(turned.Center().R, 0);
}

TEST_F(RenderPipelineTest, LightsAreAddedAsLightAndNotAsColors) {
    AddQuad(White, {0.f, 0.f, -2.f});
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{0.5f});
    EXPECT_NEAR(Render().Center().R, 127, 2) << "one light is as its color says";
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{0.5f});
    EXPECT_NEAR(Render().Center().R, PixelOf(2.f * LightOf(0.5f)), 2) << "two halves of what a display shows are not all of it";
}

TEST_F(RenderPipelineTest, AnImageUnderAWhiteLightIsShownAsItIs) {
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("image.bmp", TestAssets::MakeBmp(1, 1, {{200, 128, 40, 255}}, true)))};
    AddAmbientLight();
    const auto quad{MakeQuadMesh(White)};
    Assets->Materials.Update(quad.Material.Value, {.TextureDiffuse = texture});
    AddInstance(quad, Transform{{0.f, 0.f, -2.f}});
    const auto pixel{Render().Center()};
    EXPECT_NEAR(pixel.R, 200, 1);
    EXPECT_NEAR(pixel.G, 128, 1);
    EXPECT_NEAR(pixel.B, 40, 1);
}

TEST_F(RenderPipelineTest, AStopOfExposureDoublesTheLight) {
    AddAmbientLight();
    AddQuad(glm::vec4{0.2f, 0.2f, 0.2f, 1.f}, {0.f, 0.f, -2.f});
    auto& settings{Registry.ctx().get<ImageSettings>()};
    for (const auto& [stops, light] : {std::pair{0.f, 0.2f}, std::pair{1.f, 0.4f}, std::pair{-1.f, 0.1f}}) {
        settings.Exposure = stops;
        EXPECT_NEAR(Render().Center().R, PixelOf(light), 2) << stops;
    }
}

TEST_F(RenderPipelineTest, AColorBetweenTwoStepsOfTheImageHasSomePixelsOfBoth) {
    AddAmbientLight();
    const auto quad{MakeQuadMesh(White)};
    AddInstance(quad, Transform{{0.f, 0.f, -1.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 2.f});
    for (const float wanted : {60.f, 60.25f, 60.5f, 60.9f, 200.4f, 254.7f, 255.f}) {
        Assets->Materials.Update(quad.Material.Value, {.ColorDiffuse = glm::vec4{glm::vec3{LightOf(wanted / 255.f)}, 1.f}});
        const auto image{Render()};
        double sum{0.};
        for (const auto& pixel : image.Pixels) {
            sum += pixel.R;
            ASSERT_LT(std::abs(static_cast<float>(pixel.R) - wanted), 1.f) << wanted;
        }
        EXPECT_NEAR(sum / static_cast<double>(image.Pixels.size()), wanted, 0.1) << wanted;
    }
}

TEST_F(RenderPipelineTest, TheIntensityOfALightMultipliesItsColors) {
    AddQuad(White, {0.f, 0.f, -2.f});
    auto& light{Registry.get<DirectionalLight>(AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.2f}, glm::vec3{0.f}))};
    light.Intensity = 3.f;
    EXPECT_NEAR(Render().Center().R, PixelOf(3.f * LightOf(0.2f)), 2);
}

TEST_F(RenderPipelineTest, TheCurveLeavesTheColorsThatADisplayShows) {
    AddAmbientLight();
    AddQuad(glm::vec4{0.75f, 0.3f, 0.02f, 1.f}, {0.f, 0.f, -2.f});
    const auto computed{Render().Center()};
    Registry.ctx().get<ImageSettings>().Curve = ToneMapping::Neutral;
    EXPECT_EQ(Render().Center(), computed);
}

TEST_F(RenderPipelineTest, TheCurveKeepsTheHueOfABrightLight) {
    AddQuad(glm::vec4{0.4f, 0.2f, 0.1f, 1.f}, {0.f, 0.f, -2.f});
    Registry.get<DirectionalLight>(AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{1.f}, glm::vec3{0.f})).Intensity = 10.f;
    EXPECT_EQ(Render().Center(), (Pixel{255, 255, 255, 255})) << "cut";

    Registry.ctx().get<ImageSettings>().Curve = ToneMapping::Neutral;
    const auto pixel{Render().Center()};
    EXPECT_LT(pixel.R, 255);
    EXPECT_GT(pixel.R, pixel.G + 20);
    EXPECT_GT(pixel.G, pixel.B + 20);
}
