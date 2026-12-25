// Asks which mesh is in a pixel of small scenes.

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshStore.h"
#include "Components/MeshNode.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Support/GlmTesting.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <vector>

TEST_F(RenderPipelineTest, NothingIsPickedInAnEmptyScene) {
    RenderFrame();
    EXPECT_FALSE(Pick(32, 32).has_value());
}

TEST_F(RenderPipelineTest, APickRequestIsAnsweredOnce) {
    const auto quad{AddQuad(Red, {0.f, 0.f, -4.f})};
    RenderFrame();
    EXPECT_FALSE(Picking().Result.has_value()) << "nobody asked";
    ASSERT_TRUE(Pick(32, 32).has_value());
    // The answer is about the frame of the request: it does not change afterwards.
    Registry.destroy(quad);
    RenderFrame();
    ASSERT_TRUE(Picking().Result.has_value());
    EXPECT_TRUE(Picking().Result->Hit.has_value());
    // Once it has been taken there is no other.
    Picking().Result.reset();
    RenderFrame();
    EXPECT_FALSE(Picking().Result.has_value());
}

TEST_F(RenderPipelineTest, APickRequestUsesItsOwnView) {
    const auto quad{AddQuad(Red, {-2.f, 0.f, -4.f})};
    RenderFrame();
    RequestPick(16, 32);
    // The camera turns away before the answer.
    Registry.get<RelativeTransform>(CameraEntity).Value.Position = {500.f, 0.f, 0.f};
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    RenderFrame();
    ASSERT_TRUE(Picking().Result.value().Hit.has_value());
    EXPECT_EQ(Picking().Result->Hit->Entity, quad);
}

TEST_F(RenderPipelineTest, PicksTheMeshUnderTheCursor) {
    const auto left{AddQuad(Red, {-2.f, 0.f, -4.f})};
    const auto right{AddQuad(Green, {2.f, 0.f, -4.f})};
    RenderFrame();
    EXPECT_EQ(PickEntity(16, 32), left);
    EXPECT_EQ(PickEntity(48, 32), right);
    EXPECT_TRUE(PickEntity(32, 32) == entt::null);
    EXPECT_TRUE(PickEntity(16, 60) == entt::null);
}

TEST_F(RenderPipelineTest, PickingKnowsWhereTheMeshWasHit) {
    Registry.get<RelativeTransform>(CameraEntity).Value.Position = {3.f, 1.f, 5.f};
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    AddQuad(Red, {3.f, 1.f, -5.f}, 20.f);
    RenderFrame();
    const auto hit{Pick(48, 16)};
    ASSERT_TRUE(hit.has_value());
    // At distance 10 the view is 20 wide: a pixel is 20/64.
    constexpr glm::vec3 point{3.f + 16.5f * 20.f / 64.f, 1.f - 15.5f * 20.f / 64.f, -5.f};
    EXPECT_VEC3_NEAR(hit->Point, point, 1e-2f);
    EXPECT_NEAR(hit->Distance, glm::length(point - glm::vec3(3.f, 1.f, 5.f)), 1e-2f);
}

TEST_F(RenderPipelineTest, PickingReturnsTheNodeThatOwnsTheMesh) {
    const auto mesh{AddQuad(Red, {0.f, 0.f, -2.f})};
    const auto node{Registry.create()};
    Registry.emplace<MeshOwner>(mesh, node);
    RenderFrame();
    EXPECT_EQ(PickEntity(32, 32), node);
    Registry.destroy(node);
    EXPECT_EQ(PickEntity(32, 32), mesh) << "the owner no longer exists";
}

TEST_F(RenderPipelineTest, PickingFollowsTheShapeAndNotTheBounds) {
    const auto triangle{MakeDrawable(RawMeshData{.Vertices = {{-1.f, -1.f, 0.f}, {1.f, -1.f, 0.f}, {-1.f, 1.f, 0.f}},
                                                       .Indices = {0, 1, 2},
                                                       .TextureCoords = std::vector<glm::vec2>(3),
                                                       .Normals = std::vector<glm::vec3>(3, glm::vec3{0.f, 0.f, 1.f})}, White)};
    const auto front{AddInstance(triangle, Transform{{0.f, 0.f, -2.f}})};
    const auto back{AddQuad(Red, {0.f, 0.f, -3.f}, 2.f)};
    RenderFrame();
    EXPECT_EQ(PickEntity(20, 20), front);
    EXPECT_EQ(PickEntity(44, 44), back) << "in the bounds of the triangle, but out of it";
}

TEST_F(RenderPipelineTest, BackFacesAndHiddenMeshesAreNotPicked) {
    AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -1.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f})});
    AddQuad(White, {0.f, 0.f, -4.f});
    const auto visible{AddQuad(Green, {0.f, 0.f, -2.f})};
    AddQuad(White, {0.f, 0.f, -3.f});
    AddQuad(White, {0.f, 0.f, 2.f});
    RenderFrame();
    EXPECT_EQ(PickEntity(32, 32), visible);
}

TEST_F(RenderPipelineTest, TransparentPartsAreNotPicked) {
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("image.bmp", TestAssets::MakeBmp(4, 1, {{255, 0, 0, 255}, {255, 0, 0, 255}, {255, 0, 0, 0}, {255, 0, 0, 0}}, true)))};
    const auto mesh{MakeQuadMesh(White)};
    Assets->Materials.Update(mesh.Material.Value, MaterialAsset{.TextureDiffuse = texture, .IsMasked = true});
    const auto leaf{AddInstance(mesh, Transform{{0.f, 0.f, -1.f}})};
    const auto behind{AddQuad(Green, {0.f, 0.f, -2.f}, 2.f)};
    AddInstance({mesh.Mesh, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{1.f, 1.f, 1.f, 0.f}, .IsMasked = true})}}, Transform{{0.f, 0.f, -0.5f}});
    RenderFrame();
    EXPECT_EQ(PickEntity(16, 32), leaf);
    EXPECT_EQ(PickEntity(48, 32), behind);
}

TEST_F(RenderPipelineTest, PickingSeesTheChangesSinceTheLastFrame) {
    const auto first{AddQuad(Red, {0.f, 0.f, -2.f})};
    const auto second{AddQuad(Green, {0.f, 0.f, -3.f})};
    RenderFrame();
    ASSERT_EQ(PickEntity(32, 32), first);
    Registry.destroy(first);
    EXPECT_EQ(PickEntity(32, 32), second);
    Registry.patch<WorldTransform>(second, [](WorldTransform& transform) { transform.Value.Position = {50.f, 0.f, -3.f}; });
    EXPECT_TRUE(PickEntity(32, 32) == entt::null);
}

TEST_F(RenderPipelineTest, PickingDoesNotChangeTheImage) {
    AddAmbientLight();
    AddQuad(Red, {-2.f, 0.f, -4.f});
    AddQuad(Green, {2.f, 1.f, -4.f});
    const auto before{Render()};
    for (int i{0}; i < 8; ++i) {
        RequestPick(i * 8, 32);
        EXPECT_EQ(Render().Pixels, before.Pixels) << "in the frame of the request";
        EXPECT_EQ(Render().Pixels, before.Pixels) << "in the next frame";
    }
}

TEST_F(RenderPipelineTest, PickingUsesTheCameraAndNotOnlyItsPosition) {
    auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
    camera.Position = {200.f, 30.f, -40.f};
    camera.Rotation = glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 1.f, 0.f});// looks down +X
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    const auto quad{AddInstance(MakeQuadMesh(Red), Transform{{204.f, 32.f, -42.f}, glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 1.f, 0.f})})};
    RenderFrame();
    // Looking down +X, -Z is on the left.
    EXPECT_EQ(PickEntity(16, 48), quad);
    EXPECT_TRUE(PickEntity(48, 48) == entt::null);
    EXPECT_TRUE(PickEntity(16, 16) == entt::null);
}

TEST_F(RenderPipelineTest, PickingSeesTheSameMipmapsAsTheImage) {
    AddAmbientLight();
    // Few opaque texels: whether a pixel is transparent depends on how many of them are averaged.
    std::mt19937 random{5};
    std::vector<TestAssets::Color> texels{};
    for (int i{0}; i < 128 * 128; ++i) {
        texels.emplace_back(255, 0, 0, random() % 10 == 0 ? 255 : 0);
    }
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("image.bmp", TestAssets::MakeBmp(128, 128, texels, true)))};
    const auto mesh{MakeQuadMesh(White)};
    Assets->Materials.Update(mesh.Material.Value, MaterialAsset{.TextureDiffuse = texture, .IsMasked = true});
    // 32 x 32 pixels.
    AddInstance(mesh, Transform{{0.f, 0.f, -2.f}});
    const auto image{Render()};
    int opaque{0};
    int different{0};
    for (int y{0}; y < ViewSize; ++y) {
        for (int x{0}; x < ViewSize; ++x) {
            const auto pixel{image.At(x, y)};
            // At the edges of what is cut out only some samples of a pixel are drawn: whether it is picked can go either way.
            if (pixel.R > 0 && pixel.B > 0) {
                continue;
            }
            const bool isDrawn{!IsBackground(pixel)};
            opaque += isDrawn ? 1 : 0;
            different += Pick(x, y).has_value() != isDrawn ? 1 : 0;
        }
    }
    EXPECT_GT(opaque, 100);
    EXPECT_LT(opaque, 824);
    EXPECT_LE(different, 10);
}

TEST_F(RenderPipelineTest, PickingMatchesTheImageInEveryPixel) {
    AddAmbientLight();
    std::mt19937 random{7};
    std::uniform_real_distribution<float> offset{-1.f, 1.f};
    // The red channel identifies the quad.
    std::vector<entt::entity> quads{};
    for (int i{0}; i < 40; ++i) {
        const float distance{4.f + static_cast<float>(i) * 0.5f};
        const auto rotation{glm::angleAxis(offset(random), glm::normalize(glm::vec3{offset(random), offset(random), 0.1f}))};
        const auto mesh{MakeQuadMesh({LightOf(static_cast<float>(i + 1) * 6.f / 255.f), 1.f, 0.f, 1.f})};
        quads.push_back(AddInstance(mesh, Transform{{offset(random) * distance, offset(random) * distance, -distance}, rotation, 1.f + distance * 0.1f}));
    }
    const auto image{Render()};
    // At an edge the colors of the two sides are mixed: only where the pixels around are the same does the color tell the quad.
    const auto isInside{[&](const int x, const int y) {
        for (int near{0}; near < 9; ++near) {
            const auto nearX{std::clamp(x + near % 3 - 1, 0, ViewSize - 1)};
            const auto nearY{std::clamp(y + near / 3 - 1, 0, ViewSize - 1)};
            if (image.At(nearX, nearY) != image.At(x, y)) {
                return false;
            }
        }
        return true;
    }};
    int compared{0};
    for (int y{0}; y < ViewSize; ++y) {
        for (int x{0}; x < ViewSize; ++x) {
            if (isInside(x, y)) {
                const auto& pixel{image.At(x, y)};
                const auto expected{IsBackground(pixel) ? entt::entity{entt::null} : quads.at(static_cast<std::size_t>((pixel.R + 3) / 6 - 1))};
                EXPECT_EQ(PickEntity(x, y), expected) << x << ", " << y;
                ++compared;
            }
        }
    }
    EXPECT_GT(compared, ViewSize * ViewSize / 3);
}
