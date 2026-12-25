// Draws small scenes with the whole pipeline, and checks that what is hidden is left out, and nothing else: each image is compared with the one
// of a renderer that looks for nothing hidden.

#include "AssetStores/MeshShapes.h"
#include "Components/Camera/Camera.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Projections.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/App/RenderPipeline.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Paths.h"
#include "Resources/CullingSettings.h"
#include "Resources/DrawnParticles.h"
#include "Resources/PhysicsEffectsState.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TestDrawable.h"
#include "Systems/ParticleMeshSystem.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <array>
#include <memory>
#include <random>
#include <vector>

namespace {

// The views are numbered as they are first drawn: here there is one.
constexpr std::size_t OnlyView{0};

class OcclusionCullingTest : public RenderPipelineTest {
protected:
    void SetUp() override {
        RenderPipelineTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        AddAmbientLight();
        Reference = std::make_unique<RenderPipeline>(Registry, Device(), *Assets, *Pipelines, Framebuffers);
        Settings().Occlusion = true;
        ResizeViewport(MainView, {200, 150});
    }

    CullingSettings& Settings() { return Registry.ctx().emplace<CullingSettings>(); }

    // Behind the camera: with few instances nobody looks for the ones that are hidden.
    void AddManyOutOfSight() {
        const auto quad{MakeQuadMesh(White)};
        for (int i{0}; i < 1100; ++i) {
            AddInstance(quad, Transform{{static_cast<float>(i % 40), static_cast<float>(i / 40), 500.f}});
        }
    }

    void MoveCamera(const Transform& transform) {
        Registry.get<RelativeTransform>(CameraEntity).Value = transform;
        Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    }

    // How many pixels of this frame are not the ones that they would be without the culling.
    std::ptrdiff_t CountWrongPixels() {
        const auto image{Render()};
        Settings().Occlusion = false;
        Reference->Update(Registry);
        Settings().Occlusion = true;
        const auto expected{ReadPixels(Framebuffers.Get(MainView)->GetColorImage())};
        EXPECT_EQ(image.Pixels.size(), expected.Pixels.size());
        std::ptrdiff_t wrong{0};
        for (auto i{0uz}; i < image.Pixels.size(); ++i) {
            wrong += image.Pixels[i] != expected.Pixels[i] ? 1 : 0;
        }
        return wrong;
    }

    // What the last frame drew.
    [[nodiscard]] std::vector<entt::entity> ReadDrawn() const { return Renderer->GetGpuScene().ReadVisibleEntities(OnlyView); }

    std::unique_ptr<RenderPipeline> Reference{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// What is left out
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(OcclusionCullingTest, WhatIsBehindAWallIsNotDrawn) {
    AddManyOutOfSight();
    const auto box{MakeDrawable(MeshShapes::MakeBox(glm::vec3{0.3f}), Green)};
    const auto wall{AddQuad(Red, {0.f, 0.f, -5.f}, 3.f)};
    const auto inFront{AddInstance(box, Transform{{0.5f, 0.f, -3.f}})};
    const auto beside{AddInstance(box, Transform{{-8.f, 0.f, -9.f}})};
    std::vector<entt::entity> behind{};
    for (int i{0}; i < 20; ++i) {
        behind.push_back(AddInstance(box, Transform{{-1.5f + 0.15f * static_cast<float>(i), 0.3f, -6.f - static_cast<float>(i)}}));
    }
    // The first frame knows nothing, the second one finds what is hidden, the third one draws without it.
    for (int frame{0}; frame < 3; ++frame) {
        EXPECT_EQ(CountWrongPixels(), 0) << frame;
    }
    EXPECT_THAT(ReadDrawn(), testing::UnorderedElementsAre(wall, inFront, beside));

    // The wall goes: what it hid is there in the same frame.
    Registry.destroy(wall);
    EXPECT_EQ(CountWrongPixels(), 0);
    EXPECT_THAT(ReadDrawn(), testing::IsSupersetOf(behind));
}

TEST_F(OcclusionCullingTest, WithoutItOrWithFewInstancesAllThatIsInTheViewIsDrawn) {
    const auto wall{AddQuad(Red, {0.f, 0.f, -5.f}, 3.f)};
    const auto behind{AddQuad(Green, {0.f, 0.f, -6.f})};
    for (int frame{0}; frame < 3; ++frame) {
        Render();
    }
    EXPECT_THAT(ReadDrawn(), testing::UnorderedElementsAre(wall, behind)) << "it would cost more than it saves";
    AddManyOutOfSight();
    for (int frame{0}; frame < 3; ++frame) {
        Render();
    }
    EXPECT_THAT(ReadDrawn(), testing::UnorderedElementsAre(wall));
    Settings().Occlusion = false;
    Render();
    EXPECT_THAT(ReadDrawn(), testing::UnorderedElementsAre(wall, behind));
}

TEST_F(OcclusionCullingTest, WhatIsSeenThroughHidesNothing) {
    AddManyOutOfSight();
    const auto quad{MakeQuadMesh(White)};
    AddInstance({quad.Mesh, {Assets->Materials.Add({.ColorDiffuse = {1.f, 0.f, 0.f, 0.5f}, .IsBlended = true})}}, Transform{{0.f, 0.f, -5.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 3.f});
    const auto behind{AddQuad(Green, {0.f, 0.f, -6.f})};
    // Cut out all over: nothing of it is there.
    AddInstance({quad.Mesh, {Assets->Materials.Add({.ColorDiffuse = {1.f, 0.f, 0.f, 0.f}, .IsMasked = true})}}, Transform{{0.f, 0.f, -4.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 3.f});
    for (int frame{0}; frame < 3; ++frame) {
        EXPECT_EQ(CountWrongPixels(), 0) << frame;
    }
    EXPECT_THAT(ReadDrawn(), testing::Contains(behind));

    // The glass itself is left out behind a wall.
    const auto wall{AddQuad(Red, {0.f, 0.f, -2.f}, 5.f)};
    for (int frame{0}; frame < 3; ++frame) {
        EXPECT_EQ(CountWrongPixels(), 0) << frame;
    }
    EXPECT_THAT(ReadDrawn(), testing::UnorderedElementsAre(wall));
}

// ---------------------------------------------------------------------------------------------------------------------
// What must never be left out
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(OcclusionCullingTest, AFlatWallDoesNotHideItself) {
    AddManyOutOfSight();
    const auto wall{MakeQuadMesh(Red)};
    // Out of sight: the mesh goes with the last one that has it.
    AddInstance(wall, Transform{{0.f, 0.f, 50.f}});
    // Facing the camera its box has no thickness, and the depth that it leaves itself. Larger than the view it is all that there is.
    for (const float distance : {0.15f, 1.f, 7.3f, 33.f, 95.f}) {
        for (const float degrees : {0.f, 0.01f, 1.f}) {
            for (const float size : {0.5f, 1.01f, 3.f}) {
                const auto entity{AddInstance(wall, Transform{{0.f, 0.f, -distance}, glm::angleAxis(glm::radians(degrees), glm::vec3{0.f, 1.f, 0.f}), size * distance})};
                for (int frame{0}; frame < 4; ++frame) {
                    ASSERT_EQ(CountWrongPixels(), 0) << distance << " m, " << degrees << " degrees, size " << size << ", frame " << frame;
                    ASSERT_THAT(ReadDrawn(), testing::ElementsAre(entity)) << distance << " m, " << degrees << " degrees, size " << size << ", frame " << frame;
                }
                Registry.destroy(entity);
            }
        }
    }
}

TEST_F(OcclusionCullingTest, NorDoesItForAnOrthographicCamera) {
    AddManyOutOfSight();
    Registry.replace<Projection>(CameraEntity, Camera{.Type = CameraType::Orthographic, .FarPlaneZDistance = 400.f}.GetProjectionMatrix(1.f));
    const auto wall{MakeQuadMesh(Red)};
    AddInstance(wall, Transform{{0.f, 0.f, 50.f}});
    // Larger than the view, which is one unit wide.
    for (const float distance : {0.2f, 1.7f, 10.f, 123.4f, 390.f}) {
        const auto entity{AddInstance(wall, Transform{{0.5f, 0.5f, -distance}, glm::quat{0.f, 0.f, 0.f, 1.f}, 0.8f})};
        const auto behind{AddInstance(wall, Transform{{0.5f, 0.5f, -distance - 5.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 0.2f})};
        for (int frame{0}; frame < 5; ++frame) {
            EXPECT_EQ(CountWrongPixels(), 0) << distance << " m, frame " << frame;
        }
        EXPECT_THAT(ReadDrawn(), testing::ElementsAre(entity)) << distance;
        Registry.destroy(entity);
        Registry.destroy(behind);
    }
}

TEST_F(OcclusionCullingTest, WhatIsAroundTheCameraIsDrawn) {
    AddManyOutOfSight();
    const TestDrawable room{MakeDrawable(MeshShapes::MakeBox(glm::vec3{4.f}), Red).Mesh, {Assets->Materials.Add({.ColorDiffuse = Red, .IsTwoSided = true})}};
    AddInstance(room, Transform{{0.f, 0.f, 0.f}, glm::angleAxis(0.4f, glm::vec3{0.f, 1.f, 0.f})});
    AddQuad(Green, {0.f, 0.f, -1.f}, 0.2f);
    for (int frame{0}; frame < 4; ++frame) {
        EXPECT_EQ(CountWrongPixels(), 0) << frame;
    }
    EXPECT_EQ(ReadDrawn().size(), 2u);
}

TEST_F(OcclusionCullingTest, APlankThatGoesUnderTheCameraIsDrawn) {
    AddManyOutOfSight();
    // The part of it that is in front of the camera ends far away, behind the wall: only the corners behind the camera say that it is seen.
    const auto plank{AddInstance(MakeQuadMesh(Green), Transform{{0.f, -1.f, 0.f}, glm::angleAxis(glm::radians(-90.f), glm::vec3{1.f, 0.f, 0.f}), glm::vec3{0.3f, 50.f, 1.f}})};
    AddQuad(Red, {0.f, 4.8f, -1.f}, 5.f);
    for (int frame{0}; frame < 4; ++frame) {
        EXPECT_EQ(CountWrongPixels(), 0) << frame;
    }
    EXPECT_THAT(ReadDrawn(), testing::Contains(plank));
}

TEST_F(OcclusionCullingTest, AClothOnTheGpuThatComesOutFromBehindAWallIsThereAtOnce) {
    AddManyOutOfSight();
    AddQuad(Red, {-3.f, 0.f, -4.f}, 2.f);
    ParticleMeshSystem particleMeshes{Device(), Assets->Meshes, Assets->Materials, Paths::GetSpirvDirectory()};
    Registry.ctx().emplace<DrawnParticles>();
    const auto cloth{Registry.create()};
    TransformUtils::AddTransform(Registry, cloth, Transform{});
    PhysicsFactory::AddCloth(Registry, cloth, {.Size = {1.f, 1.f}, .Segments = {1, 1}, .Pins = ClothPins::None});
    Registry.emplace<EffectBody>(cloth).Particles = {.First = 0, .Count = 4};
    GpuBuffer positions{Device(), GpuBufferUsage::Storage};
    const auto place{[&](const float x) {
        positions.SetData(std::array{glm::vec4{x, 0.f, -5.f, 1.f}, glm::vec4{x + 1.f, 0.f, -5.f, 1.f}, glm::vec4{x, 1.f, -5.f, 1.f}, glm::vec4{x + 1.f, 1.f, -5.f, 1.f}});
        Registry.ctx().insert_or_assign(PhysicsEffectsState{.PositionBuffer = &positions, .PreviousPositionBuffer = &positions});
        particleMeshes.Update(Registry);
    }};
    for (int frame{0}; frame < 4; ++frame) {
        place(-3.f);
        EXPECT_EQ(CountWrongPixels(), 0) << frame;
    }
    const auto drawnBefore{ReadDrawn().size()};
    place(1.f);
    EXPECT_EQ(CountWrongPixels(), 0);
    EXPECT_EQ(ReadDrawn().size(), drawnBefore + 1);
}

namespace {

class RandomOcclusionTest : public OcclusionCullingTest, public testing::WithParamInterface<int> {};

}

TEST_P(RandomOcclusionTest, NothingIsEverMissing) {
    std::mt19937 random{static_cast<unsigned int>(GetParam())};
    std::uniform_real_distribution<float> unit{-1.f, 1.f};
    const auto turn{[&] { return glm::angleAxis(3.f * unit(random), glm::normalize(glm::vec3{unit(random), unit(random), 1.1f})); }};
    const auto place{[&] { return Transform{{12.f * unit(random), 6.f * unit(random), 12.f * unit(random)}, turn(), glm::vec3{0.1f} + glm::abs(glm::vec3{unit(random), unit(random), unit(random)})}; }};
    std::vector<TestDrawable> drawables{};
    for (int i{0}; i < 12; ++i) {
        const glm::vec4 color{std::abs(unit(random)), std::abs(unit(random)), std::abs(unit(random)), 1.f};
        drawables.push_back(i % 3 == 0 ? MakeQuadMesh(color) : MakeDrawable(MeshShapes::MakeBox(glm::vec3{0.5f}), color));
    }
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 1500; ++i) {
        entities.push_back(AddInstance(drawables[random() % drawables.size()], place()));
    }
    // Some walls, which hide much of the rest.
    for (int i{0}; i < 12; ++i) {
        auto wall{place()};
        wall.Scale = glm::vec3{4.f};
        AddInstance(drawables[0], wall);
    }
    std::size_t fewest{entities.size()};
    for (int frame{0}; frame < 30; ++frame) {
        // It moves a little, or jumps somewhere else.
        const auto camera{Registry.get<RelativeTransform>(CameraEntity).Value};
        MoveCamera(frame % 6 == 5 ? Transform{{10.f * unit(random), 3.f * unit(random), 10.f * unit(random)}, turn()}
                                  : Transform{camera.Position + 0.2f * glm::vec3{unit(random), unit(random), unit(random)}, camera.Rotation * glm::angleAxis(0.05f * unit(random), glm::vec3{0.f, 1.f, 0.f})});
        for (int i{0}; i < 100; ++i) {
            Registry.patch<WorldTransform>(entities[random() % entities.size()], [&](WorldTransform& transform) { transform.Value = place(); });
        }
        // Some go and others come: the instances change place.
        for (int i{0}; i < 10; ++i) {
            const auto gone{random() % entities.size()};
            Registry.destroy(entities[gone]);
            entities[gone] = AddInstance(drawables[random() % drawables.size()], place());
        }
        if (frame % 10 == 9) {
            ResizeViewport(MainView, {150 + 37 * (frame / 10), 120 + 11 * (frame / 10)});
        }
        EXPECT_EQ(CountWrongPixels(), 0) << frame;
        fewest = std::min(fewest, ReadDrawn().size());
    }
    EXPECT_LT(fewest, 700u) << "it hides nothing: the test proves nothing";
}

INSTANTIATE_TEST_SUITE_P(Scenes, RandomOcclusionTest, testing::Range(0, 12));
