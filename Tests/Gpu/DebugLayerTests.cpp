// Renders small scenes with the layers that help to debug: the culling, the lines.

#include "Camera/CameraFactory.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Debug/Components/DebugView.h"
#include "Debug/Draw/DebugLines.h"
#include "Rendering/CullingCounts.h"
#include "Resources/CullingSettings.h"
#include "Resources/FrameTime.h"
#include "Resources/ImageSettings.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <limits>

// ---------------------------------------------------------------------------------------------------------------------
// Culling debug view
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CullingDebugViewTest : public RenderPipelineTest {
protected:
    // The view is on the camera itself, as in CullingPanel.
    entt::entity AddDebugCamera(const glm::vec3 position, const float fov = 90.f) {
        const auto debugCamera{CameraFactory::CreateGameCamera(Registry, position, {.FovDegrees = fov, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
        auto& view{Registry.emplace<View>(debugCamera)};
        view.Viewpoint = debugCamera;
        view.Output = DebugOutput;
        Registry.emplace<DebugView>(debugCamera, DebugView{.ShownCullingViewpoint = CameraEntity});
        view.Layers.Add(RenderLayer::Culling);
        return debugCamera;
    }

    // The colors of VE::Culling, over the blue background.
    static bool IsKeptColor(const Pixel& pixel) { return pixel.G > 60 && pixel.R < 40; }
    static bool IsCulledColor(const Pixel& pixel) { return pixel.R > 60 && pixel.G < 40; }
};

}

TEST_F(CullingDebugViewTest, MeshesKeptByTheEditorCameraAreGreen) {
    AddQuad(White, {0.f, 0.f, -10.f}, 3.f);
    AddDebugCamera({0.f, 0.f, 5.f});
    const auto image{Render(DebugOutput)};
    EXPECT_GT(image.Count(IsKeptColor), 20);
    EXPECT_EQ(image.Count(IsCulledColor), 0);
}

TEST_F(CullingDebugViewTest, MeshesCulledByTheEditorCameraAreRed) {
    AddQuad(White, {0.f, 0.f, 10.f}, 3.f);
    AddDebugCamera({0.f, 0.f, 30.f});
    const auto image{Render(DebugOutput)};
    EXPECT_GT(image.Count(IsCulledColor), 20);
    EXPECT_EQ(image.Count(IsKeptColor), 0);
}

TEST_F(CullingDebugViewTest, ACulledMeshIsStillDrawnUnderItsColor) {
    AddAmbientLight();
    AddQuad(Green, {0.f, 0.f, 10.f}, 3.f);
    const auto debugCamera{AddDebugCamera({0.f, 0.f, 30.f})};
    Registry.get<View>(debugCamera).Layers.Add(RenderLayer::SceneMeshes);
    const auto center{Render(DebugOutput).Center()};
    EXPECT_GT(center.G, 100) << "the green of the quad";
    EXPECT_GT(center.R, 60) << "the red over it";
}

TEST_F(CullingDebugViewTest, MeshesUseTheProjectionOfTheDebugCamera) {
    AddQuad(White, {0.f, 0.f, -10.f}, 1.5f);
    AddDebugCamera({0.f, 0.f, 0.f}, 45.f);// the editor camera has a 90 degrees FOV
    const auto image{Render(DebugOutput)};
    // The right edge of the quad is drawn at x = 43.6 with a FOV of 45 degrees, at x = 36.8 with 90: beyond it there is the halo,
    // not the color of the inside.
    EXPECT_EQ(image.At(41, 32), image.Center());
    EXPECT_NE(image.At(50, 32), image.Center());
}

TEST_F(CullingDebugViewTest, CountsWhatTheEditorCameraKeeps) {
    AddQuad(White, {0.f, 0.f, -10.f});
    AddQuad(White, {0.f, 0.f, 10.f});
    AddQuad(White, {0.f, 0.f, 20.f});
    AddDebugCamera({0.f, 0.f, 30.f});
    Render(DebugOutput);
    const auto* const counts{Registry.ctx().find<const CullingCounts>()};
    ASSERT_NE(counts, nullptr);
    EXPECT_EQ(counts->Instances, 3u);
    EXPECT_EQ(counts->KeptInstances, 1u);
    EXPECT_EQ(counts->Triangles, 6u);
    EXPECT_EQ(counts->KeptTriangles, 2u);
}

TEST_F(CullingDebugViewTest, WhatTheEditorCameraDoesNotSeeForAWallIsRed) {
    // Out of sight: with few instances nobody looks for the ones that are hidden.
    const auto filler{MakeQuadMesh(White)};
    for (int i{0}; i < 1100; ++i) {
        AddInstance(filler, Transform{{0.f, 0.f, 1000.f}});
    }
    AddQuad(White, {0.f, 0.f, -5.f}, 3.f);
    AddQuad(White, {0.f, 0.f, -10.f}, 3.f);
    // Between the two, it sees the second one.
    AddDebugCamera({0.f, 0.f, -7.f});
    for (int frame{0}; frame < 3; ++frame) {
        Render(DebugOutput);
    }
    const auto hidden{Render(DebugOutput)};
    EXPECT_GT(hidden.Count(IsCulledColor), 100);
    EXPECT_EQ(hidden.Count(IsKeptColor), 0);
    EXPECT_EQ(Registry.ctx().get<const CullingCounts>().KeptInstances, 1u) << "the wall";

    Registry.ctx().emplace<CullingSettings>().Occlusion = false;
    const auto all{Render(DebugOutput)};
    EXPECT_GT(all.Count(IsKeptColor), 100);
    EXPECT_EQ(all.Count(IsCulledColor), 0);
    EXPECT_EQ(Registry.ctx().get<const CullingCounts>().KeptInstances, 2u);
}

TEST_F(CullingDebugViewTest, TheViewCanBeOnAnotherEntity) {
    AddQuad(White, {0.f, 0.f, -10.f}, 3.f);
    const auto debugCamera{CameraFactory::CreateGameCamera(Registry, {0.f, 0.f, 5.f}, {.FovDegrees = 90.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
    const auto view{AddView(debugCamera, DebugOutput, RenderLayer::Culling)};
    Registry.emplace<DebugView>(view, DebugView{.ShownCullingViewpoint = CameraEntity});
    EXPECT_GT(Render(DebugOutput).Count(IsKeptColor), 20);
}

// ---------------------------------------------------------------------------------------------------------------------
// Debug lines
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class DebugLineTest : public RenderPipelineTest {
protected:
    void SetUp() override {
        RenderPipelineTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Registry.get<View>(ViewEntity).Layers.Add(RenderLayer::DebugLines);
        Registry.ctx().emplace<FrameTime>().DeltaSeconds = 0.5f;
    }

    void AddLine(const float durationSeconds = 0.f, const glm::vec3 color = {0.f, 1.f, 0.f}, const float y = 0.f) {
        Lines().Add({-5.f, y, -10.f}, {5.f, y, -10.f}, color, durationSeconds);
    }

    DebugLines& Lines() { return Registry.ctx().emplace<DebugLines>(); }

    static bool IsLine(const Pixel& pixel) { return pixel == Pixel{0, 255, 0, 255}; }
};

}

TEST_F(DebugLineTest, IsDrawn) {
    AddLine();
    // Half of the width of the view.
    EXPECT_NEAR(Render().Count(IsLine), 32, 2);
}

TEST_F(DebugLineTest, IsHiddenByWhatIsInFrontOfIt) {
    AddAmbientLight();
    // The line is at z = -10, across half of the view. A quad covers the middle quarter of it, tilted so that its edges are in the pixels.
    const auto quad{AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -8.f}, glm::angleAxis(glm::radians(10.f), glm::vec3{0.f, 0.f, 1.f}), 2.f})};
    AddLine(1000.f);
    const auto image{Render()};
    EXPECT_EQ(image.Center(), (Pixel{255, 0, 0, 255}));
    // Where some of the quad is in a pixel, there is no line.
    EXPECT_NEAR(image.Count(IsLine), 16, 2);
    Registry.patch<WorldTransform>(quad, [](WorldTransform& transform) { transform.Value.Position.z = -12.f; });
    EXPECT_NEAR(Render().Count(IsLine), 32, 2) << "in front of it";
}

TEST_F(DebugLineTest, IsNotExposedAsTheScene) {
    Registry.ctx().get<ImageSettings>() = {.Exposure = -8.f, .Curve = ToneMapping::Neutral};
    AddLine();
    EXPECT_NEAR(Render().Count(IsLine), 32, 2);
}

TEST_F(DebugLineTest, EveryLineHasItsColor) {
    for (int i{0}; i < 4; ++i) {
        AddLine(0.f, i % 2 == 0 ? glm::vec3{0.f, 1.f, 0.f} : glm::vec3{1.f, 0.f, 1.f}, static_cast<float>(i) * 2.f);
    }
    const auto image{Render()};
    EXPECT_NEAR(image.Count(IsLine), 64, 4);
    EXPECT_NEAR(image.Count([](const Pixel& pixel) { return pixel == Pixel{255, 0, 255, 255}; }), 64, 4);
}

TEST_F(DebugLineTest, WithoutADurationLastsOneFrame) {
    AddLine();
    EXPECT_GT(Render().Count(IsLine), 0);
    EXPECT_EQ(Render().Count(IsLine), 0);
    EXPECT_TRUE(Lines().Lines.empty());
}

TEST_F(DebugLineTest, LastsAsLongAsAsked) {
    // Frames of half a second.
    AddLine(1.5f);
    for (int frame{0}; frame < 3; ++frame) {
        EXPECT_GT(Render().Count(IsLine), 0) << frame;
    }
    EXPECT_EQ(Render().Count(IsLine), 0);
}

TEST_F(DebugLineTest, EveryLineHasItsDuration) {
    AddLine(0.f, {0.f, 1.f, 0.f}, -4.f);
    AddLine(1.f, {0.f, 1.f, 0.f}, 4.f);
    EXPECT_NEAR(Render().Count(IsLine), 64, 4);
    EXPECT_NEAR(Render().Count(IsLine), 32, 2);
    EXPECT_EQ(Render().Count(IsLine), 0);
}

TEST_F(DebugLineTest, CanLastForever) {
    AddLine(std::numeric_limits<float>::infinity());
    for (int frame{0}; frame < 10; ++frame) {
        EXPECT_GT(Render().Count(IsLine), 0);
    }
}

TEST_F(DebugLineTest, IsDrawnOnlyInTheViewsWithTheLayer) {
    AddLine(1.f);
    AddView(CameraEntity, DebugOutput, RenderLayer::SceneMeshes);
    RequestPick(32, 32);
    EXPECT_NEAR(Render().Count(IsLine), 32, 2);
    EXPECT_EQ(Render(DebugOutput).Count(IsLine), 0);
}

TEST_F(DebugLineTest, IsDrawnInAllTheViewsBeforeItEnds) {
    AddLine();
    AddView(CameraEntity, DebugOutput, RenderLayer::DebugLines);
    EXPECT_GT(Render().Count(IsLine), 0);
    EXPECT_GT(ReadPixels(Framebuffers.Get(DebugOutput)->GetColorImage()).Count(IsLine), 0);
}

TEST_F(DebugLineTest, EndsEvenIfNoViewShowsIt) {
    Registry.get<View>(ViewEntity).Layers = RenderLayers::Of({RenderLayer::SceneMeshes});
    AddLine();
    Render();
    EXPECT_TRUE(Lines().Lines.empty());
}
