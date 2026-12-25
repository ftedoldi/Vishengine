// Renders small scenes and checks the edges of the surfaces, and the ones that are seen through.

#include "Components/Lights/DirectionalLight.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Rendering/SceneTarget.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"
#include "Support/TestDrawable.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <ranges>
#include <vector>

// ---------------------------------------------------------------------------------------------------------------------
// Smooth edges
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// How much of a pixel is red and not blue, as the light that is shown.
float RedShareOf(const Pixel& pixel) { return LightOf(static_cast<float>(pixel.R) / 255.f); }

// How many pixels are in each step between the background, blue, and what is red: 0 for none of the samples, 4 for all.
std::array<int, 5> CountSteps(const PixelImage& image) {
    std::array<int, 5> steps{};
    for (const auto& pixel : image.Pixels) {
        const auto step{4.f * RedShareOf(pixel)};
        EXPECT_NEAR(step, std::round(step), 0.1f);
        EXPECT_NEAR(RedShareOf(pixel) + LightOf(static_cast<float>(pixel.B) / 255.f), 1.f, 0.02f) << "nothing is lost";
        ++steps[static_cast<std::size_t>(std::round(step))];
    }
    return steps;
}

}

TEST_F(RenderPipelineTest, TheEdgesOfAMeshAreSmooth) {
    AddAmbientLight();
    // Tilted by 10 degrees: its edges cross the pixels at every height.
    AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -2.f}, glm::angleAxis(glm::radians(10.f), glm::vec3{0.f, 0.f, 1.f})});
    const auto steps{CountSteps(Render())};
    for (const auto step : {1, 2, 3}) {
        EXPECT_GT(steps[static_cast<std::size_t>(step)], 10) << step;
    }
    EXPECT_GT(steps[4], 800) << "inside it is what it was";
}

TEST_F(RenderPipelineTest, TheEdgesOfWhatIsVeryBrightAreSmoothToo) {
    // A hundred times as bright as white. A mean of the light would be white with a single sample.
    Registry.get<DirectionalLight>(AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{1.f}, glm::vec3{0.f})).Intensity = 100.f;
    AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -2.f}, glm::angleAxis(glm::radians(10.f), glm::vec3{0.f, 0.f, 1.f})});
    const auto steps{CountSteps(Render())};
    for (const auto step : {1, 2, 3}) {
        EXPECT_GT(steps[static_cast<std::size_t>(step)], 10) << step;
    }
}

TEST_F(RenderPipelineTest, TheEdgesOfWhatIsCutOutAreSmooth) {
    AddAmbientLight();
    // Half of it is cut out, and the edge is tilted with the mesh.
    std::vector<TestAssets::Color> texels(16, TestAssets::Color{255, 0, 0, 0});
    std::ranges::fill(texels | std::views::drop(8), TestAssets::Color{255, 0, 0, 255});
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("leaf.bmp", TestAssets::MakeBmp(16, 1, texels, true)))};
    const TestDrawable leaf{MakeQuadMesh(White).Mesh, {Assets->Materials.Add({.TextureDiffuse = texture, .IsMasked = true})}};
    // Larger than the view: the only edge in it is the one of what is cut out.
    AddInstance(leaf, Transform{{0.f, 0.f, -2.f}, glm::angleAxis(glm::radians(10.f), glm::vec3{0.f, 0.f, 1.f}), 4.f});
    const auto steps{CountSteps(Render())};
    EXPECT_GT(steps[1] + steps[2] + steps[3], 20);
    EXPECT_LT(steps[1] + steps[2] + steps[3], 300) << "only at the edge";
    EXPECT_GT(steps[0], 1000);
    EXPECT_GT(steps[4], 1000);
}

TEST_F(RenderPipelineTest, TheImagesOfTheBlendedSurfacesAreMadeWhenTheyAreNeeded) {
    SceneTarget target{Device(), {ViewSize, ViewSize}, glm::vec4{0.f}};
    EXPECT_EQ(target.GetColor().GetWidth(), static_cast<uint32_t>(ViewSize));
    EXPECT_EQ(target.GetAccumulatedColor().GetWidth(), 1u);
    target.BindBlended();
    EXPECT_EQ(target.GetAccumulatedColor().GetWidth(), static_cast<uint32_t>(ViewSize));
    target.Resize({2 * ViewSize, ViewSize});
    target.BindBlended();
    EXPECT_EQ(target.GetAccumulatedWeight().GetWidth(), 2u * static_cast<uint32_t>(ViewSize));
    EXPECT_EQ(target.GetDepth().GetWidth(), 2u * static_cast<uint32_t>(ViewSize));
}

// ---------------------------------------------------------------------------------------------------------------------
// Blended surfaces
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class BlendingTest : public RenderPipelineTest {
protected:
    void SetUp() override {
        RenderPipelineTest::SetUp();
        if (!IsSkipped()) {
            // The light of a surface is its color.
            Sun = AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{1.f}, glm::vec3{0.f});
        }
    }

    entt::entity AddBlended(const glm::vec3 color, const float alpha, const glm::vec3 position, const float scale = 1.f) {
        const TestDrawable drawable{MakeQuadMesh(White).Mesh, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{color, alpha}, .IsBlended = true})}};
        return AddInstance(drawable, Transform{position, glm::quat{0.f, 0.f, 0.f, 1.f}, scale});
    }

    entt::entity Sun{};
};

}

TEST_F(BlendingTest, ASurfaceHidesAsMuchAsItsAlpha) {
    AddBlended({1.f, 0.f, 0.f}, 0.25f, {0.f, 0.f, -4.f});
    const auto image{Render()};
    EXPECT_NEAR(image.Center().R, PixelOf(0.25f), 2);
    EXPECT_EQ(image.Center().G, 0);
    EXPECT_NEAR(image.Center().B, PixelOf(0.75f), 2) << "the background";
    EXPECT_TRUE(IsBackground(image.At(4, 4)));
}

TEST_F(BlendingTest, WhatIsSolidIsSeenBehindAndHidesInFront) {
    AddBlended({1.f, 0.f, 0.f}, 0.5f, {0.f, 0.f, -4.f});
    const auto solid{AddQuad(Green, {0.f, 0.f, -8.f})};
    const auto behind{Render().Center()};
    EXPECT_NEAR(behind.R, PixelOf(0.5f), 2);
    EXPECT_NEAR(behind.G, PixelOf(0.5f), 2);
    EXPECT_EQ(behind.B, 0);
    Registry.patch<WorldTransform>(solid, [](WorldTransform& transform) { transform.Value.Position.z = -2.f; });
    EXPECT_EQ(Render().Center(), (Pixel{0, 255, 0, 255}));
}

TEST_F(BlendingTest, TheOrderOfTheSurfacesDoesNotMatter) {
    const auto render{[&](const bool isNearFirst) {
        std::array surfaces{std::pair{glm::vec3{1.f, 0.f, 0.f}, -3.f}, std::pair{glm::vec3{0.f, 1.f, 0.f}, -9.f}};
        std::vector<entt::entity> entities{};
        for (auto i{0uz}; i < surfaces.size(); ++i) {
            const auto& [color, z]{surfaces[isNearFirst ? i : surfaces.size() - 1 - i]};
            entities.push_back(AddBlended(color, 0.5f, {0.f, 0.f, z}, 2.f));
        }
        const auto pixel{Render().Center()};
        Registry.destroy(entities.begin(), entities.end());
        return pixel;
    }};
    const auto nearFirst{render(true)};
    const auto farFirst{render(false)};
    EXPECT_NEAR(nearFirst.R, farFirst.R, 1);
    EXPECT_NEAR(nearFirst.G, farFirst.G, 1);
    // A quarter of the background is left, exactly; of the rest, the nearer surface has more.
    EXPECT_NEAR(nearFirst.B, PixelOf(0.25f), 2);
    EXPECT_GT(nearFirst.R, nearFirst.G + 50);
    // Drawn one over the other they would be a half and a quarter.
    EXPECT_NEAR(LightOf(static_cast<float>(nearFirst.R) / 255.f) + LightOf(static_cast<float>(nearFirst.G) / 255.f), 0.75f, 0.02f);
}

TEST_F(BlendingTest, FaintAndFarSurfacesKeepTheirColor) {
    // Where the numbers of 16 bits are the smallest.
    AddBlended({1.f, 1.f, 0.f}, 0.05f, {0.f, 0.f, -90.f}, 50.f);
    const auto pixel{Render().Center()};
    EXPECT_NEAR(pixel.R, PixelOf(0.05f), 3);
    EXPECT_NEAR(pixel.B, PixelOf(0.95f), 2);
}

TEST_F(BlendingTest, SurfacesAsBrightAsAnythingStayInTheImage) {
    Registry.get<DirectionalLight>(Sun).Intensity = 1000.f;
    for (int i{0}; i < 30; ++i) {
        AddBlended({1.f, 1.f, 1.f}, 0.9f, {0.f, 0.f, -0.5f - 0.01f * static_cast<float>(i)});
    }
    EXPECT_EQ(Render().Center(), (Pixel{255, 255, 255, 255})) << "not black: a number that is none";
}

TEST_F(BlendingTest, TheOpacityCountsWithTheAlphaOfTheTexture) {
    const TempDirectory directory{};
    // Of 60% everywhere: 153 of 255.
    const auto texture{Assets->Textures.Load(directory.Write("glass.bmp", TestAssets::MakeBmp(4, 4, std::vector(16, TestAssets::Color{255, 0, 0, 153}), true)))};
    ASSERT_TRUE(Assets->Textures.Get(texture)->GetAlpha().IsTranslucent);
    const TestDrawable drawable{MakeQuadMesh(White).Mesh, {Assets->Materials.Add({.TextureDiffuse = texture, .IsBlended = true, .Opacity = 0.5f})}};
    AddInstance(drawable, Transform{{0.f, 0.f, -4.f}});
    const auto pixel{Render().Center()};
    EXPECT_NEAR(pixel.R, PixelOf(0.3f), 2);
    EXPECT_NEAR(pixel.B, PixelOf(0.7f), 2);
}

TEST_F(BlendingTest, WithTheLastBlendedSurfaceItsLayerGoes) {
    const auto surface{AddBlended({1.f, 0.f, 0.f}, 0.5f, {0.f, 0.f, -4.f})};
    ASSERT_FALSE(IsBackground(Render().Center()));
    Registry.destroy(surface);
    EXPECT_EQ(Render().Count(IsBackground), ViewSize * ViewSize);
}
