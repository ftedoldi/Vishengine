// Renders small scenes and checks their shadows.

#include "AssetStores/MeshShapes.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Mesh.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/App/RenderPipeline.h"
#include "Platform/Paths.h"
#include "Rendering/PipelineSet.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"
#include "Support/TestDrawable.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <ranges>
#include <vector>

namespace {

// A wall at z = -10 lit from the left; the occluder at (-5, 0, -5) casts its shadow on the center of the wall.
class ShadowTest : public RenderPipelineTest {
protected:
    void SetUp() override {
        RenderPipelineTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Light = AddDirectionalLight({1.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
        AddShadows(Light);
        AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    }

    // At 45 degrees, as a display shows it.
    static constexpr int Lit{219};

    entt::entity Light{};
};

}

TEST_F(ShadowTest, WithoutOccludersEverythingIsLit) {
    const auto image{Render()};
    EXPECT_GT(image.Count([](const Pixel& pixel) { return std::abs(pixel.R - Lit) <= 4; }), ViewSize * ViewSize * 95 / 100) << "no shadow acne";
}

TEST_F(ShadowTest, AnOccluderCastsItsShadow) {
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    const auto image{Render()};
    EXPECT_LT(image.Center().R, 10);
    EXPECT_NEAR(image.At(56, 32).R, Lit, 4);
    EXPECT_NEAR(image.At(32, 56).R, Lit, 4);
}

TEST_F(ShadowTest, AmongTooManyLightsTheOneWithTheShadowsStays) {
    // Black, and added after it.
    for (uint32_t i{0}; i < VE::Scene::MaxDirectionalLights; ++i) {
        AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{0.f});
    }
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    const auto image{Render()};
    EXPECT_NEAR(image.At(56, 32).R, Lit, 4) << "it still shines";
    EXPECT_LT(image.Center().R, 10) << "with its shadows";
}

TEST_F(ShadowTest, ATwoSidedOccluderCastsItsShadowFromItsBack) {
    // It shows its back to the light.
    const auto occluder{MakeQuadMesh(White)};
    AddInstance(occluder, Transform{{-5.f, 0.f, -5.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f}), 1.5f});
    EXPECT_NEAR(Render().Center().R, Lit, 4) << "the back of a one-sided material is not drawn into the shadow map";
    // After the commands were made: the batches are no longer in order of sides.
    Assets->Materials.Update(occluder.Material.Value, {.ColorDiffuse = White, .IsTwoSided = true});
    const auto image{Render()};
    EXPECT_LT(image.Center().R, 10);
    EXPECT_NEAR(image.At(32, 56).R, Lit, 4);
}

TEST_F(ShadowTest, EveryOccluderUsesItsOwnTransform) {
    // Neither the first nor the last mesh drawn into the shadow map.
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    AddQuad(White, {0.f, 0.f, 50.f}, 0.1f);
    const auto image{Render()};
    EXPECT_LT(image.Center().R, 10);
    EXPECT_NEAR(image.At(32, 56).R, Lit, 4);
}

TEST_F(ShadowTest, ObjectsOutsideTheViewCastShadows) {
    // Behind the camera, on the line from the center of the wall to the light.
    const auto occluder{AddQuad(White, {-12.f, 0.f, 2.f}, 1.5f)};
    EXPECT_LT(Render().Center().R, 10);
    // Views are numbered in the order they are drawn: the shadow maps first. The last one has all of the view.
    EXPECT_THAT(Renderer->GetGpuScene().ReadVisibleEntities(ShadowMaps.size() - 1), testing::Contains(occluder));
    EXPECT_THAT(Renderer->GetGpuScene().ReadVisibleEntities(ShadowMaps.size()), testing::Not(testing::Contains(occluder)));
}

// Culling is only an optimization: neither the image nor the shadow map may change.
class CullingEquivalenceTest : public ShadowTest, public testing::WithParamInterface<int> {};

TEST_P(CullingEquivalenceTest, GivesTheSameResultAsDrawingEverything) {
    std::mt19937 random{static_cast<unsigned>(GetParam())};
    std::uniform_real_distribution<float> position{-150.f, 150.f};
    std::uniform_real_distribution<float> unit{-1.f, 1.f};
    auto& settings{Registry.get<DirectionalLight>(Light)};
    settings.Ambient = glm::vec3{0.3f};
    settings.ShadowRange = 40.f + 40.f * std::abs(unit(random));
    const auto randomRotation{[&] {
        return glm::normalize(glm::angleAxis(glm::radians(180.f * unit(random)), glm::vec3{0.f, 1.f, 0.f}) *
                              glm::angleAxis(glm::radians(80.f * unit(random)), glm::vec3{1.f, 0.f, 0.f}));
    }};
    Registry.get<RelativeTransform>(Light).Value.Rotation = randomRotation();
    Registry.emplace_or_replace<TransformDirtyFlag>(Light);
    auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
    camera.Position = {30.f * unit(random), 10.f * unit(random), 30.f * unit(random)};
    camera.Rotation = randomRotation();

    const auto meshView{Registry.view<Mesh>()};
    Registry.destroy(meshView.begin(), meshView.end());
    std::vector<TestDrawable> quads{};
    for (int i{0}; i < 12; ++i) {
        quads.push_back(MakeQuadMesh(glm::vec4{std::abs(unit(random)), std::abs(unit(random)), std::abs(unit(random)), 1.f}));
    }
    for (int i{0}; i < 3000; ++i) {
        AddInstance(quads[random() % quads.size()],
                    Transform{{position(random), position(random) * 0.5f, position(random)},
                              glm::normalize(glm::angleAxis(3.14f * unit(random), glm::normalize(glm::vec3{unit(random), unit(random), 1.1f}))),
                              1.f + 8.f * std::abs(unit(random))});
    }

    // A renderer whose culling shader accepts everything: the one of the engine with the test of the planes that always passes, which the
    // build compiles (Tests/CMakeLists.txt).
    const PipelineSet everythingPipelines{Device(), Paths::GetSpirvDirectory(), ShaderFile("CullEverything.spv")};
    RenderPipeline everythingRenderer{Registry, Device(), *Assets, everythingPipelines, Framebuffers};

    // The largest one, which has the most of the scene.
    constexpr auto lastMap{ShadowMaps.size() - 1};
    const auto readShadowMap{[this] { return ReadDepths(Framebuffers.Get(ShadowMaps[lastMap])->GetDepthImage()); }};

    const auto culledImage{Render()};
    const auto culledShadowMap{readShadowMap()};
    const auto& scene{Renderer->GetGpuScene()};
    EXPECT_LT(scene.ReadVisibleEntities(lastMap).size(), 1500u) << "most of the scene is outside the volume of the light";
    EXPECT_LT(scene.ReadVisibleEntities(lastMap + 1).size(), 1500u) << "most of the scene is outside the view";
    EXPECT_GT(scene.ReadVisibleEntities(lastMap).size(), 0u);

    everythingRenderer.Update(Registry);
    EXPECT_EQ(everythingRenderer.GetGpuScene().ReadVisibleEntities(0).size(), 3000u);
    const auto image{ReadPixels(Framebuffers.Get(MainView)->GetColorImage())};
    const auto shadowMap{readShadowMap()};
    ASSERT_GT(std::ranges::count_if(shadowMap, [](const float depth) { return depth != VE::DepthRange::FarthestDepth; }), 10000) << "the test needs something in the shadow map";

    std::size_t differentTexels{0};
    for (std::size_t i{0}; i < shadowMap.size(); ++i) {
        differentTexels += shadowMap[i] != culledShadowMap[i] ? 1 : 0;
    }
    EXPECT_EQ(differentTexels, 0u);
    std::size_t differentPixels{0};
    for (std::size_t i{0}; i < image.Pixels.size(); ++i) {
        differentPixels += image.Pixels[i] != culledImage.Pixels[i] ? 1 : 0;
    }
    EXPECT_EQ(differentPixels, 0u);
}

INSTANTIATE_TEST_SUITE_P(RandomScenes, CullingEquivalenceTest, testing::Range(0, 20));

TEST_F(ShadowTest, AmbientLightReachesTheShadows) {
    Registry.get<DirectionalLight>(Light).Ambient = glm::vec3{0.2f};
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    EXPECT_NEAR(Render().Center().R, 51, 4);
}

TEST_F(ShadowTest, OtherLightsAreNotShadowed) {
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, {0.f, 0.5f, 0.f});
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    const auto pixel{Render().Center()};
    EXPECT_LT(pixel.R, 10);
    EXPECT_NEAR(pixel.G, 127, 4);
}

TEST_F(ShadowTest, ShadowsMoveWithTheOccluder) {
    const auto occluder{AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f)};
    ASSERT_LT(Render().Center().R, 10);
    Registry.patch<WorldTransform>(occluder, [](WorldTransform& transform) { transform.Value.Position = {-5.f, 5.f, -5.f}; });
    const auto image{Render()};
    EXPECT_NEAR(image.Center().R, Lit, 4);
    EXPECT_LT(image.At(32, 48).R, 10);
}

TEST_F(ShadowTest, BeyondTheRangeEverythingIsLit) {
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    Registry.get<DirectionalLight>(Light).ShadowRange = 3.f;
    const auto image{Render()};
    EXPECT_GT(image.Count([](const Pixel& pixel) { return std::abs(pixel.R - Lit) <= 4; }), ViewSize * ViewSize * 85 / 100) << "all but the occluder itself";
}

TEST_F(ShadowTest, LightPassesWhereATextureIsCutOut) {
    // A texture whose left half is cut out. Of many texels: at the edge they are mixed.
    std::vector<TestAssets::Color> texels(32, TestAssets::Color{255, 255, 255, 0});
    std::ranges::fill(texels | std::views::drop(16), TestAssets::Color{255, 255, 255, 255});
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("leaf.bmp", TestAssets::MakeBmp(32, 1, texels, true)))};
    ASSERT_TRUE(Assets->Textures.Get(texture)->GetAlpha().IsMasked);
    const auto occluder{MakeQuadMesh(White)};
    AddInstance(occluder, Transform{{-5.f, 0.f, -5.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 3.f});
    const auto countShadow{[this] { return Render().Count([](const Pixel& pixel) { return pixel.R < 10; }); }};
    const auto whole{countShadow()};
    Assets->Materials.Update(occluder.Material.Value, {.TextureDiffuse = texture, .IsMasked = true});
    const auto half{countShadow()};
    EXPECT_NEAR(half, 0.5 * whole, 0.1 * whole);
}

TEST_F(ShadowTest, WhatIsBlendedCastsNoShadow) {
    const auto occluder{MakeQuadMesh(White)};
    AddInstance(occluder, Transform{{-5.f, 0.f, -5.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 1.5f});
    ASSERT_LT(Render().Center().R, 10);
    Assets->Materials.Update(occluder.Material.Value, {.ColorDiffuse = White, .IsBlended = true});
    EXPECT_NEAR(Render().Center().R, Lit, 4);
}

TEST_F(ShadowTest, TheShadowOfAThingBeginsWhereItTouches) {
    // A box on a floor, lit from the left and from above: the floor on its right is in the shadow from the edge of the box on.
    RemoveShadows();
    Registry.destroy(Light);
    const auto sun{AddDirectionalLight({1.f, -1.f, 0.f}, glm::vec3{0.f}, glm::vec3{1.f})};
    AddShadows(sun);
    const auto down{glm::angleAxis(glm::radians(-90.f), glm::vec3{1.f, 0.f, 0.f})};
    AddInstance(MakeQuadMesh(White), Transform{{0.f, -2.f, -6.f}, down, 6.f});
    AddInstance(MakeDrawable(MeshShapes::MakeBox(glm::vec3{1.f}), Red), Transform{{0.f, -1.f, -6.f}});
    // The floor under the view, two meters away: 32 texels of the image for each of its halves.
    const auto image{Render()};
    // On the ray to a point of the floor in front of the face of the box, which is at a depth of 5.
    const auto floorAt{[&image](const float x, const float z) {
        const auto toPixel{[](const float slope) { return static_cast<int>((slope * 0.5f + 0.5f) * static_cast<float>(ViewSize)); }};
        return image.At(toPixel(x / z), toPixel(-2.f / z));
    }};
    EXPECT_LT(floorAt(1.15f, 5.5f).R, 60) << "next to the box, in its shadow";
    EXPECT_GT(floorAt(-1.6f, 5.5f).R, 180) << "on the side of the light";
}

TEST_F(ShadowTest, DeletingTheLightIsSafe) {
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    RenderFrame();
    Registry.destroy(Light);
    EXPECT_EQ(Render().Center(), (Pixel{0, 0, 0, 255}));
}

TEST_F(ShadowTest, RemovingTheLightComponentIsSafe) {
    RenderFrame();
    Registry.remove<DirectionalLight>(Light);
    EXPECT_EQ(Render().Center(), (Pixel{0, 0, 0, 255}));
}

TEST_F(ShadowTest, WithoutShadowMapsEverythingIsLit) {
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    RemoveShadows();
    EXPECT_NEAR(Render().Center().R, Lit, 4);
}

TEST_F(ShadowTest, TheShadowMapIsDrawnBeforeItIsUsed) {
    // Whatever the order of the views: here the one of the shadow map is the last one.
    const auto camera{CameraEntity};
    RemoveShadows();
    Registry.destroy(ViewEntity);
    AddShadows(Light);
    ViewEntity = AddView(camera, MainView, RenderLayer::SceneMeshes);
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    EXPECT_LT(Render().Center().R, 10) << "correct since the very first frame";
}
