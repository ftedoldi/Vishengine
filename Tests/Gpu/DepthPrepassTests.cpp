// Renders small scenes and checks that the light is drawn where the depth prepass drew the surfaces: a depth that is not the same to the
// last bit would leave a hole.

#include "AssetStores/MeshShapes.h"
#include "Components/Camera/Camera.h"
#include "Components/Projections.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Coordinates/Transform.h"
#include "Resources/InstancedMeshes.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TestDrawable.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <vector>

namespace {

class DepthPrepassTest : public RenderPipelineTest {
protected:
    void SetUp() override {
        RenderPipelineTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        AddAmbientLight();
        // Not along an axis: every matrix has numbers that are rounded.
        auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
        camera = Transform{{0.31f, -0.17f, 0.23f}, glm::angleAxis(0.37f, glm::normalize(glm::vec3{0.3f, 1.f, 0.2f}))};
        Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
        ResizeViewport(MainView, {600, 600});
        _camera = camera;
    }

    // In front of the camera: at a distance, and as far from its middle.
    [[nodiscard]] Transform InFront(const glm::vec3 offset, const glm::quat& rotation, const glm::vec3 scale) const {
        return Transform{_camera.Position + _camera.Rotation * offset, _camera.Rotation * rotation, scale};
    }

    // Behind everything, larger than the view.
    void AddWall(const float distance) { AddInstance(MakeQuadMesh(Red), InFront({0.f, 0.f, -distance}, glm::quat{0.f, 0.f, 0.f, 1.f}, glm::vec3{3.f * distance})); }

    // Many of a drawable, each turned and stretched in its own way, one in two mirrored.
    void AddMany(const TestDrawable& drawable, const float width, const float size) {
        std::uniform_real_distribution<float> unit{-1.f, 1.f};
        for (int i{0}; i < 150; ++i) {
            const auto rotation{glm::angleAxis(3.f * unit(_random), glm::normalize(glm::vec3{unit(_random), unit(_random), 1.1f}))};
            const glm::vec3 scale{size * (1.5f + unit(_random)), size * (1.5f + unit(_random)), (i % 2 == 0 ? size : -size) * (1.5f + unit(_random))};
            AddInstance(drawable, InFront({width * unit(_random), width * unit(_random), -5.f + 3.f * unit(_random)}, rotation, scale));
        }
    }

    // How many pixels show the background, which nothing leaves free.
    int CountHoles() {
        const auto image{Render()};
        EXPECT_EQ(image.Width, 600);
        return static_cast<int>(std::ranges::count_if(image.Pixels, [](const Pixel& pixel) { return pixel.B > 0; }));
    }

    // Where the camera is, in the world.
    Transform _camera{};

private:
    std::mt19937 _random{7};
};

}

TEST_F(DepthPrepassTest, WhatItDrawsIsLitWithoutHoles) {
    AddWall(20.f);
    AddMany(MakeDrawable(MeshShapes::MakeBox(glm::vec3{0.5f}), Green), 4.f, 0.5f);
    EXPECT_EQ(CountHoles(), 0);
}

TEST_F(DepthPrepassTest, TheTwoSidedAndTheMaskedSurfacesAreLitToo) {
    AddWall(20.f);
    const auto quad{MakeQuadMesh(Green)};
    AddMany({quad.Mesh, {Assets->Materials.Add({.ColorDiffuse = Green, .IsTwoSided = true})}}, 4.f, 0.4f);
    AddMany({quad.Mesh, {Assets->Materials.Add({.ColorDiffuse = Green, .IsTwoSided = true, .IsMasked = true})}}, 4.f, 0.4f);
    EXPECT_EQ(CountHoles(), 0);
}

TEST_F(DepthPrepassTest, WhatIsCutOutShowsASurfaceOfTheSameDepth) {
    // As shutters on a wall: nothing tells the two apart but the texture.
    const auto quad{MakeQuadMesh(Red)};
    const auto pose{InFront({0.f, 0.f, -5.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, glm::vec3{15.f})};
    AddInstance(quad, pose);
    AddInstance({quad.Mesh, {Assets->Materials.Add({.ColorDiffuse = {0.f, 1.f, 0.f, 0.05f}, .IsMasked = true})}}, pose);
    EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, FarAwayTheNearerOfTwoWallsIsSeen) {
    AddAmbientLight();
    // The farther one is drawn last: it would be seen if they had the same depth.
    for (const float distance : {10.f, 50.f, 95.f}) {
        const auto near{AddQuad(Red, {0.f, 0.f, -distance}, distance)};
        const auto far{AddQuad(Green, {0.f, 0.f, -distance - 0.001f}, distance)};
        EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255})) << distance;
        Registry.destroy(near);
        Registry.destroy(far);
    }
}

TEST_F(DepthPrepassTest, TheInstancesWithoutAnEntityAreLitToo) {
    AddWall(20.f);
    const auto sphere{MakeDrawable(MeshShapes::MakeSphere(1.f, 16, 8), Green)};
    std::vector<glm::vec3> positions{};
    for (int row{0}; row < 10; ++row) {
        for (int column{0}; column < 20; ++column) {
            const auto x{static_cast<float>(column)};
            const auto y{static_cast<float>(row)};
            positions.push_back(_camera.Position + _camera.Rotation * glm::vec3{-4.f + 0.41f * x, -4.f + 0.83f * y, -5.f - 0.013f * (20.f * y + x)});
        }
    }
    auto& instanced{Registry.ctx().emplace<InstancedMeshes>()};
    instanced.Positions = positions;
    instanced.Meshes.push_back({.Owner = Registry.create(), .Mesh = sphere.Mesh.Value, .Material = sphere.Material.Value, .Scale = 0.37f, .Count = 200});
    EXPECT_EQ(CountHoles(), 0);
}

TEST_F(DepthPrepassTest, AnOrthographicCameraSeesNoHolesEither) {
    Registry.replace<Projection>(CameraEntity, Camera{.Type = CameraType::Orthographic, .FarPlaneZDistance = 50.f}.GetProjectionMatrix(1.f));
    AddWall(20.f);
    AddMany(MakeDrawable(MeshShapes::MakeBox(glm::vec3{0.5f}), Green), 0.5f, 0.05f);
    EXPECT_EQ(CountHoles(), 0);
}
