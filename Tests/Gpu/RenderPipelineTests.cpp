// Renders small scenes and checks the resulting pixels: the meshes, the materials, the views.

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshShapes.h"
#include "AssetStores/MeshStore.h"
#include "Camera/CameraFactory.h"
#include "Components/Material.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/App/RenderPipeline.h"
#include "Core/EntityUtils.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/ModelLoader.h"
#include "Core/TransformUtils.h"
#include "Debug/Draw/DebugLines.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Paths.h"
#include "Platform/Profiler.h"
#include "Resources/DrawnParticles.h"
#include "Resources/FrameTime.h"
#include "Resources/InstancedMeshes.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Support/GpuTest.h"
#include "Support/RenderPipelineTest.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"
#include "Support/TestDrawable.h"
#include "Systems/ParticleMeshSystem.h"
#include "Systems/PhysicsEffectsSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RenderPipelineTest, AnEmptySceneShowsTheBackground) {
    EXPECT_EQ(Render().Count(IsBackground), ViewSize * ViewSize);
}

TEST_F(RenderPipelineTest, DrawsAMeshAtItsPosition) {
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f});
    const auto image{Render()};
    EXPECT_EQ(image.Center(), (Pixel{255, 0, 0, 255}));
    EXPECT_TRUE(IsBackground(image.At(2, 2)));
    // The quad covers half of the view on both axes.
    EXPECT_NEAR(image.Count([](const Pixel& pixel) { return pixel.R == 255; }), static_cast<double>(ViewSize * ViewSize) / 4.0, 64);
}

TEST_F(RenderPipelineTest, AppliesPositionRotationAndScale) {
    AddAmbientLight();
    // Twice as large, moved to the upper right quarter, upside down (a half turn around Z keeps it facing the camera).
    AddInstance(MakeQuadMesh(Red), Transform{{2.f, 2.f, -4.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 0.f, 1.f}), 2.f});
    const auto image{Render()};
    EXPECT_EQ(image.At(48, 48), (Pixel{255, 0, 0, 255}));
    EXPECT_TRUE(IsBackground(image.At(16, 48)));
    EXPECT_TRUE(IsBackground(image.At(48, 16)));
    EXPECT_TRUE(IsBackground(image.At(16, 16)));
}

TEST_F(RenderPipelineTest, ANonUniformScaleIsAppliedAlongEachAxis) {
    AddAmbientLight();
    // The view is 8 units wide and high there: 6 units by 2.
    AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -4.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, {3.f, 1.f, 5.f}});
    const auto image{Render()};
    EXPECT_EQ(image.At(10, 32), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(54, 38), (Pixel{255, 0, 0, 255}));
    EXPECT_TRUE(IsBackground(image.At(5, 32)));
    EXPECT_TRUE(IsBackground(image.At(32, 42)));
}

TEST_F(RenderPipelineTest, UnderANonUniformScaleTheNormalsStayPerpendicular) {
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
    // A slope of 45 degrees. Twice as high, it faces the light more: 2 along Z for each 1 along Y.
    const auto normal{glm::normalize(glm::vec3{0.f, 1.f, 1.f})};
    const auto slope{MakeDrawable(RawMeshData{.Vertices = {{-1.f, -1.f, 1.f}, {1.f, -1.f, 1.f}, {1.f, 1.f, -1.f}, {-1.f, 1.f, -1.f}},
                                              .Indices = {0, 1, 2, 0, 2, 3},
                                              .TextureCoords = std::vector<glm::vec2>(4),
                                              .Normals = std::vector(4, normal)},
                                  White)};
    const auto entity{AddInstance(slope, Transform{{0.f, 0.f, -4.f}})};
    EXPECT_NEAR(Render().Center().R, PixelOf(1.f / std::sqrt(2.f)), 2);
    Registry.patch<WorldTransform>(entity, [](WorldTransform& transform) { transform.Value.Scale = {1.f, 2.f, 1.f}; });
    EXPECT_NEAR(Render().Center().R, PixelOf(2.f / std::sqrt(5.f)), 2);
}

TEST_F(RenderPipelineTest, AMeshWithoutSizeAlongAnAxisIsLitAsAFlatOne) {
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
    // A disc that faces the camera: around its border the normals of the sphere have nothing along the axis that is gone. Exactly, as in the
    // file of a model: a little less than nothing would face the other way.
    auto sphere{MeshShapes::MakeSphere(1.f, 16, 8)};
    for (auto& normal : sphere.Normals) {
        normal.y = std::abs(normal.y) < 1e-6f ? 0.f : normal.y;
    }
    AddInstance(MakeDrawable(std::move(sphere), White),
                Transform{{0.f, 0.f, -4.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{1.f, 0.f, 0.f}), {3.f, 0.f, 3.f}});
    const auto image{Render()};
    EXPECT_EQ(image.Center(), (Pixel{255, 255, 255, 255}));
    EXPECT_EQ(image.At(32, 13), (Pixel{255, 255, 255, 255})) << "near its border";
    // Nothing is darker than the mean of the light and of the background, at the edges.
    EXPECT_EQ(image.Count([](const Pixel& pixel) { return pixel.B < 250; }), 0);
}

TEST_F(RenderPipelineTest, BackFacesAreNotDrawn) {
    AddAmbientLight();
    AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -2.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f})});
    EXPECT_TRUE(IsBackground(Render().Center()));
}

TEST_F(RenderPipelineTest, ClosedShapesAreSeenFromEverySide) {
    AddAmbientLight();
    for (auto&& [name, geometry] : {std::pair{"box", MeshShapes::MakeBox(glm::vec3{0.5f})}, std::pair{"sphere", MeshShapes::MakeSphere(0.5f)}}) {
        // Each its own: the mesh and the material are released with the last entity that uses them.
        const auto node{Registry.create()};
        MeshNodeFactory::AddMeshes(Registry, node, Assets->Meshes, std::vector<MeshNodeFactory::MeshPart>{{Assets->Meshes.Add(RawMeshData{geometry}), Assets->Materials.Add({.ColorDiffuse = Red})}});
        for (const auto& rotation : {glm::quat{0.f, 0.f, 0.f, 1.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f}),
                                     glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f}), glm::angleAxis(glm::radians(90.f), glm::vec3{1.f, 0.f, 0.f}),
                                     glm::angleAxis(glm::radians(-90.f), glm::vec3{1.f, 0.f, 0.f})}) {
            SCOPED_TRACE(name);
            TransformUtils::SetRelativeTransform(Registry, node, Transform{{0.f, 0.f, -3.f}, rotation});
            const auto image{Render()};
            EXPECT_EQ(image.Center(), (Pixel{255, 0, 0, 255}));
            EXPECT_TRUE(IsBackground(image.At(2, 2)));
        }
        EntityUtils::DestroyHierarchy(Registry, node);
    }
}

TEST_F(RenderPipelineTest, OnlyTheMeshesInTheViewAreSubmitted) {
    AddAmbientLight();
    const auto visible{AddQuad(Red, {0.f, 0.f, -2.f})};
    AddQuad(Red, {0.f, 0.f, 2.f});
    AddQuad(Red, {50.f, 0.f, -2.f});
    const auto atTheBorder{AddQuad(Red, {2.5f, 0.f, -2.f})};
    RenderFrame();
    EXPECT_THAT(Renderer->GetGpuScene().ReadVisibleEntities(0), testing::UnorderedElementsAre(visible, atTheBorder));
}

TEST_F(RenderPipelineTest, MeshesFollowTheirTransform) {
    AddAmbientLight();
    const auto quad{AddQuad(Red, {-2.f, 0.f, -4.f})};
    ASSERT_EQ(Render().At(16, 32), (Pixel{255, 0, 0, 255}));
    Registry.patch<WorldTransform>(quad, [](WorldTransform& transform) { transform.Value.Position = {2.f, 0.f, -4.f}; });
    const auto image{Render()};
    EXPECT_TRUE(IsBackground(image.At(16, 32)));
    EXPECT_EQ(image.At(48, 32), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, MeshesAddedAfterOthersWereDeletedAreDrawn) {
    AddAmbientLight();
    for (int i{0}; i < 5; ++i) {
        const auto red{AddQuad(Red, {0.f, 0.f, -2.f})};
        ASSERT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
        Registry.destroy(red);
        const auto green{AddQuad(Green, {0.f, 0.f, -2.f})};
        ASSERT_EQ(Render().Center(), (Pixel{0, 255, 0, 255}));
        Registry.destroy(green);
        ASSERT_TRUE(IsBackground(Render().Center()));
    }
}

TEST_F(RenderPipelineTest, TheGeometryBuffersCanGrowBetweenFrames) {
    // The color depends on the normals, and on the texture coordinates for the textured quad.
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
    AddQuad(Red, {-2.f, 0.f, -4.f});
    Render();
    RawMeshData large{};
    large.Vertices.resize(200000, glm::vec3{0.f, 0.f, 500.f});
    large.TextureCoords.resize(200000);
    large.Normals.resize(200000);
    large.Indices.resize(600000, 0);
    AddInstance(MakeDrawable(std::move(large), White), Transform{});
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("image.bmp", TestAssets::MakeBmp(4, 1, {{0, 255, 0, 255}, {0, 255, 0, 255}, {255, 0, 0, 255}, {255, 0, 0, 255}}, true)))};
    const auto textured{MakeQuadMesh(White)};
    Assets->Materials.Update(textured.Material.Value, MaterialAsset{.TextureDiffuse = texture});
    AddInstance(textured, Transform{{2.f, 0.f, -4.f}});
    const auto image{Render()};
    EXPECT_NEAR(image.At(16, 32).R, 255, 2);
    EXPECT_NEAR(image.At(44, 32).G, 255, 2) << "left half of the texture";
    EXPECT_NEAR(image.At(52, 32).R, 255, 2) << "right half of the texture";
}

TEST_F(RenderPipelineTest, CloserMeshesHideFartherOnes) {
    AddAmbientLight();
    AddQuad(Green, {0.f, 0.f, -3.f});
    AddQuad(Red, {0.f, 0.f, -2.f}, 0.5f);
    AddQuad(White, {0.f, 0.f, -4.f});
    EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, InstancesOfAMeshAreAllDrawn) {
    AddAmbientLight();
    const auto mesh{MakeQuadMesh(Red)};
    for (const float x : {-1.f, 1.f}) {
        for (const float y : {-1.f, 1.f}) {
            AddInstance(mesh, Transform{{x * 2.f, y * 2.f, -4.f}});
        }
    }
    const auto image{Render()};
    for (const int x : {16, 48}) {
        for (const int y : {16, 48}) {
            EXPECT_EQ(image.At(x, y), (Pixel{255, 0, 0, 255})) << x << ", " << y;
        }
    }
    EXPECT_TRUE(IsBackground(image.Center()));
}

TEST_F(RenderPipelineTest, EveryMeshUsesItsOwnMaterialAndInstances) {
    AddAmbientLight();
    const auto red{MakeQuadMesh(Red)};
    const auto green{MakeQuadMesh(Green)};
    AddInstance(red, Transform{{-2.f, -2.f, -4.f}});
    AddInstance(green, Transform{{2.f, -2.f, -4.f}});
    AddInstance(red, Transform{{2.f, 2.f, -4.f}});
    AddInstance(green, Transform{{-2.f, 2.f, -4.f}});
    const auto image{Render()};
    EXPECT_EQ(image.At(16, 16), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(48, 16), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(48, 48), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(16, 48), (Pixel{0, 255, 0, 255}));
}

TEST_F(RenderPipelineTest, AnInstanceWithoutAnEntityIsDrawnAndIsPickedAsItsOwner) {
    AddAmbientLight();
    const auto red{MakeQuadMesh(Red)};
    const auto entity{AddInstance(red, Transform{{0.f, 0.f, -8.f}})};
    const auto owner{Registry.create()};
    const std::vector<glm::vec3> positions{{-2.f, 0.f, -4.f}, {2.f, 2.f, -4.f}};
    auto& instanced{Registry.ctx().emplace<InstancedMeshes>()};
    instanced.Positions = positions;
    instanced.Meshes.push_back({.Owner = owner, .Mesh = red.Mesh.Value, .Material = MakeQuadMesh(Green).Material.Value, .Count = 2});

    const auto image{Render()};
    EXPECT_EQ(image.At(16, 32), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(48, 48), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.Center(), (Pixel{255, 0, 0, 255}));
    EXPECT_TRUE(IsBackground(image.At(48, 16)));
    EXPECT_EQ(PickEntity(16, 32), owner);
    EXPECT_EQ(PickEntity(48, 48), owner);
    EXPECT_EQ(PickEntity(ViewSize / 2, ViewSize / 2), entity);
}

TEST_F(RenderPipelineTest, TheInstanceBufferGrows) {
    AddAmbientLight();
    const auto mesh{MakeQuadMesh(Red)};
    // More than the initial capacity (4096 instances), all outside the view but the first and the last one.
    AddInstance(mesh, Transform{{-2.f, 0.f, -4.f}});
    for (int i{0}; i < 10000; ++i) {
        AddInstance(mesh, Transform{{0.f, 0.f, 100.f}});
    }
    AddInstance(mesh, Transform{{2.f, 0.f, -4.f}});
    for (int frame{0}; frame < 3; ++frame) {
        const auto image{Render()};
        EXPECT_EQ(image.At(16, 32), (Pixel{255, 0, 0, 255}));
        EXPECT_EQ(image.At(48, 32), (Pixel{255, 0, 0, 255}));
    }
}

TEST_F(RenderPipelineTest, TheInstanceBufferCanGrowBetweenTwoPasses) {
    AddAmbientLight();
    const auto light{AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{0.f})};
    AddShadows(light);
    const auto mesh{MakeQuadMesh(Red)};
    AddInstance(mesh, Transform{{0.f, 0.f, -2.f}});
    // Each pass fits in the initial buffer, both together do not.
    for (int i{0}; i < 3000; ++i) {
        AddInstance(mesh, Transform{{0.f, 0.f, 100.f}});
    }
    EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, ManyMeshesWithInterleavedInstancesAreDrawnCorrectly) {
    AddAmbientLight();
    // An 8 x 8 grid: every cell has its own color, every mesh several instances created in a scattered order.
    std::vector<TestDrawable> meshes{};
    for (int i{0}; i < 8; ++i) {
        meshes.push_back(MakeQuadMesh(glm::vec4{(i & 1) ? 1.f : 0.f, (i & 2) ? 1.f : 0.f, (i & 4) ? 1.f : 0.f, 1.f}));
    }
    const auto unused{MakeQuadMesh(White)};
    static_cast<void>(unused);
    for (int i{0}; i < 64; ++i) {
        const int cell{(i * 37) % 64};
        const int x{cell % 8};
        const int y{cell / 8};
        AddInstance(meshes[static_cast<std::size_t>((x + y) % 8)], Transform{{-7.f + 2.f * static_cast<float>(x), -7.f + 2.f * static_cast<float>(y), -8.f}});
    }
    const auto image{Render()};
    for (int y{0}; y < 8; ++y) {
        for (int x{0}; x < 8; ++x) {
            const int color{(x + y) % 8};
            const Pixel expected{static_cast<uint8_t>((color & 1) ? 255 : 0), static_cast<uint8_t>((color & 2) ? 255 : 0), static_cast<uint8_t>((color & 4) ? 255 : 0), 255};
            EXPECT_EQ(image.At(x * 8 + 4, y * 8 + 4), expected) << x << ", " << y;
        }
    }
}

TEST_F(RenderPipelineTest, DestroyedMeshesDisappear) {
    AddAmbientLight();
    const auto quad{AddQuad(Red, {0.f, 0.f, -2.f})};
    ASSERT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
    Registry.destroy(quad);
    EXPECT_TRUE(IsBackground(Render().Center()));
}

// ---------------------------------------------------------------------------------------------------------------------
// Materials
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RenderPipelineTest, NothingIsDrawnWhereAMaterialIsCutOut) {
    AddAmbientLight();
    constexpr glm::vec4 color{1.f, 0.f, 0.f, 0.05f};
    const auto quad{MakeQuadMesh(color)};
    AddInstance(quad, Transform{{0.f, 0.f, -2.f}});
    EXPECT_EQ(Render().Center().R, 255) << "the alpha of an opaque material does not count";
    Assets->Materials.Update(quad.Material.Value, {.ColorDiffuse = color, .IsMasked = true});
    EXPECT_TRUE(IsBackground(Render().Center()));
}

TEST_F(RenderPipelineTest, AMeshCanHaveSeveralMaterials) {
    AddAmbientLight();
    const auto red{MakeQuadMesh(Red)};
    const TestDrawable green{red.Mesh, {Assets->Materials.Add({.ColorDiffuse = Green})}};
    AddInstance(red, Transform{{-2.f, 0.f, -4.f}});
    const auto right{AddInstance(green, Transform{{2.f, 0.f, -4.f}})};
    auto image{Render()};
    EXPECT_EQ(image.At(16, 32), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(48, 32), (Pixel{0, 255, 0, 255}));
    // Painted.
    Registry.replace<Material>(right, red.Material);
    image = Render();
    EXPECT_EQ(image.At(48, 32), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, ChangingAMaterialChangesAllItsInstances) {
    AddAmbientLight();
    const auto quad{MakeQuadMesh(Red)};
    AddInstance(quad, Transform{{-2.f, 0.f, -4.f}});
    AddInstance(quad, Transform{{2.f, 0.f, -4.f}});
    Render();
    Assets->Materials.Update(quad.Material.Value, {.ColorDiffuse = Green});
    const auto image{Render()};
    EXPECT_EQ(image.At(16, 32), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(48, 32), (Pixel{0, 255, 0, 255}));
}

TEST_F(RenderPipelineTest, ATwoSidedMaterialIsSeenAndPickedFromBehind) {
    AddAmbientLight();
    // Turned by 180 degrees around Y: both quads show their back to the camera.
    const auto turned{glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f})};
    const auto oneSided{AddInstance(MakeQuadMesh(Red), Transform{{-2.f, 0.f, -4.f}, turned})};
    const auto sheet{MakeQuadMesh(Green)};
    Assets->Materials.Update(sheet.Material.Value, {.ColorDiffuse = Green, .IsTwoSided = true});
    const auto twoSided{AddInstance(sheet, Transform{{2.f, 0.f, -4.f}, turned})};

    const auto image{Render()};
    EXPECT_TRUE(IsBackground(image.At(16, 32))) << "the back of a one-sided material is not drawn";
    EXPECT_EQ(image.At(48, 32), (Pixel{0, 255, 0, 255}));
    EXPECT_TRUE(PickEntity(16, 32) == entt::null);
    EXPECT_EQ(PickEntity(48, 32), twoSided);
    EXPECT_TRUE(Registry.valid(oneSided));
}

TEST_F(RenderPipelineTest, TheBackOfATwoSidedMaterialIsLitFromItsOwnSide) {
    // The light goes the way the camera looks: it shines on what the camera sees, front or back.
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
    const auto sheet{MakeQuadMesh(Green)};
    Assets->Materials.Update(sheet.Material.Value, {.ColorDiffuse = Green, .IsTwoSided = true});
    AddInstance(sheet, Transform{{-2.f, 0.f, -4.f}});
    AddInstance(sheet, Transform{{2.f, 0.f, -4.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f})});
    const auto image{Render()};
    EXPECT_EQ(image.At(16, 32), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(48, 32), (Pixel{0, 255, 0, 255})) << "its normal points away from the light, but this is its other side";
}

TEST_F(RenderPipelineTest, DiffuseTexturesReplaceTheColor) {
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("image.bmp", TestAssets::MakeBmp(1, 1, {{0, 255, 0, 255}}, true)).string())};
    AddAmbientLight();
    const auto textured{MakeQuadMesh(Red)};
    MaterialAsset material{};
    material.ColorDiffuse = Red;
    material.TextureDiffuse = texture;
    Assets->Materials.Update(textured.Material.Value, material);
    AddInstance(textured, Transform{{-2.f, 0.f, -4.f}});
    AddQuad(Red, {2.f, 0.f, -4.f});

    const auto image{Render()};
    EXPECT_EQ(image.At(16, 32), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(48, 32), (Pixel{255, 0, 0, 255})) << "a mesh without texture must not use the one of another mesh";
}

namespace {

class ModelTextureOrientation : public RenderPipelineTest {
protected:
    // The image of a model whose texture is red at the top and green at the bottom.
    PixelImage RenderModel(const bool isEmbedded) {
        const TempDirectory directory{};
        constexpr TestAssets::Color red{255, 0, 0, 255};
        constexpr TestAssets::Color green{0, 255, 0, 255};
        const auto bmp{TestAssets::MakeBmp(1, 8, {red, red, red, red, green, green, green, green}, true)};
        directory.Write("image.bmp", bmp);
        const TestAssets::GltfQuads model{
                .Nodes = R"({"name": "Quad", "mesh": 0, "translation": [0, 0, -2]})",
                .Materials = R"({"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}})",
                .ImageUri = isEmbedded ? "data:image/bmp;base64," + TestAssets::Base64(bmp) : "image.bmp"};
        AddAmbientLight();
        ModelLoader loader{Registry, *Assets};
        EXPECT_TRUE(loader.ImportModel(directory.Write("model.gltf", model.ToJson()).string()));
        return Render();
    }
};

}

TEST_F(ModelTextureOrientation, EmbeddedTexturesAreUpright) {
    const auto image{RenderModel(true)};
    EXPECT_GT(image.At(32, 44).R, 200) << "top";
    EXPECT_GT(image.At(32, 20).G, 200) << "bottom";
}

TEST_F(ModelTextureOrientation, TexturesOfObjModelsAreUpright) {
    // In OBJ files the texture origin is the bottom-left corner instead.
    const TempDirectory directory{};
    directory.Write("image.bmp", TestAssets::MakeBmp(1, 4, {{255, 0, 0, 255}, {255, 0, 0, 255}, {0, 255, 0, 255}, {0, 255, 0, 255}}, true));
    directory.Write("model.mtl", "newmtl Textured\nKd 1 1 1\nmap_Kd image.bmp\n");
    const auto model{directory.Write("model.obj", "mtllib model.mtl\nusemtl Textured\n"
                                                  "v -1 -1 -2\nv 1 -1 -2\nv 1 1 -2\nv -1 1 -2\n"
                                                  "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\n"
                                                  "f 1/1/1 2/2/1 3/3/1 4/4/1\n")};
    AddAmbientLight();
    ModelLoader loader{Registry, *Assets};
    ASSERT_TRUE(loader.ImportModel(model));
    const auto image{Render()};
    EXPECT_GT(image.At(32, 44).R, 200) << "top";
    EXPECT_GT(image.At(32, 20).G, 200) << "bottom";
}

TEST_F(ModelTextureOrientation, TexturesLoadedFromFilesAreUpright) {
    const auto image{RenderModel(false)};
    EXPECT_GT(image.At(32, 44).R, 200) << "top";
    EXPECT_GT(image.At(32, 20).G, 200) << "bottom";
}

// ---------------------------------------------------------------------------------------------------------------------
// Views
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RenderPipelineTest, EachViewUsesItsOwnCamera) {
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f});
    AddQuad(Green, {100.f, 0.f, -2.f});
    const auto otherCamera{CameraFactory::CreateGameCamera(Registry, {100.f, 0.f, 0.f}, {.FovDegrees = 90.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 100.f}, 1.f)};
    AddView(otherCamera, DebugOutput, RenderLayer::SceneMeshes);
    EXPECT_EQ(Render(MainView).Center(), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(Render(DebugOutput).Center(), (Pixel{0, 255, 0, 255}));
}

TEST_F(RenderPipelineTest, ADeletedViewpointIsSkipped) {
    Registry.destroy(CameraEntity);
    EXPECT_NO_FATAL_FAILURE(RenderFrame());
}

TEST_F(RenderPipelineTest, AViewpointWithoutProjectionIsSkipped) {
    Registry.remove<Projection>(CameraEntity);
    EXPECT_NO_FATAL_FAILURE(RenderFrame());
}

TEST_F(RenderPipelineTest, ViewportResizesAreAppliedByTheNextFrame) {
    RenderFrame();
    const auto* const framebuffer{Framebuffers.Get(MainView)};
    ResizeViewport(MainView, {100, 40});
    EXPECT_EQ(framebuffer->GetColorImage().GetWidth(), static_cast<uint32_t>(ViewSize)) << "the current image is still being displayed";
    const auto image{Render()};
    EXPECT_EQ(image.Width, 100);
    EXPECT_EQ(image.Height, 40);
    EXPECT_EQ(image.Count(IsBackground), 100 * 40);
}

TEST_F(RenderPipelineTest, OnlyTheLastResizeCounts) {
    ResizeViewport(MainView, {100, 40});
    ResizeViewport(MainView, {30, 20});
    EXPECT_EQ(Render().Width, 30);
}

TEST_F(RenderPipelineTest, InvalidSizesAreIgnored) {
    ResizeViewport(MainView, {0, 40});
    EXPECT_EQ(Render().Width, ViewSize);
    ResizeViewport(MainView, {-10, -10});
    EXPECT_EQ(Render().Width, ViewSize);
}

TEST_F(RenderPipelineTest, TheShadowMapIsNeverResized) {
    ResizeViewport(ShadowMaps.front(), {100, 40});
    RenderFrame();
    EXPECT_EQ(Framebuffers.Get(ShadowMaps.front())->GetDepthImage().GetWidth(), VE::Scene::ShadowMapSize);
}

TEST_F(RenderPipelineTest, ATargetWithoutAFramebufferIsSkipped) {
    AddView(CameraEntity, Handle<Framebuffer>{}, RenderLayer::SceneMeshes);
    AddView(CameraEntity, Handle<Framebuffer>{9, 1}, RenderLayer::DebugLines);
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f});
    EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, AnEmptySceneCanBeRendered) {
    entt::registry registry{};
    const AssetLibrary assets{registry, Device()};
    RenderPipeline pipeline{registry, Device(), assets, *Pipelines, Framebuffers};
    EXPECT_NO_FATAL_FAILURE(pipeline.Update(registry));
}

TEST_F(RenderPipelineTest, AllTheLayersOfATargetAreDrawnIntoIt) {
    // The scene first.
    auto& view{Registry.get<View>(ViewEntity)};
    view.Layers.Add(RenderLayer::DebugLines);
    view.Layers.Add(RenderLayer::Culling);
    AddAmbientLight();
    AddQuad(Red, {-2.f, 0.f, -4.f});
    Registry.ctx().emplace<DebugLines>().Add({0.f, 3.f, -4.f}, {3.f, 3.f, -4.f}, {1.f, 0.f, 1.f});
    const auto image{Render()};
    // The red of the quad, with the green of the culling colors over it.
    const auto& quad{image.At(16, 32)};
    EXPECT_GT(quad.R, 100);
    EXPECT_LT(quad.R, 200);
    EXPECT_GT(quad.G, 60);
    EXPECT_LT(quad.G, 140);
    EXPECT_GT(image.Count([](const Pixel& pixel) { return pixel == Pixel{255, 0, 255, 255}; }), 15);
}

TEST_F(RenderPipelineTest, GpuTimingsAreRecorded) {
    for (int frame{0}; frame < 3; ++frame) {
        RenderFrame();
        Device().FlushAndWait();
    }
    const auto& entries{Profiler::GetEntries()};
    float sum{0.f};
    for (const std::string_view pass : {"Shadow pass (GPU)", "Depth prepass (GPU)", "Scene pass (GPU)", "Tone mapping (GPU)", "Debug pass (GPU)"}) {
        const auto entry{std::ranges::find(entries, pass, &ProfilerEntry::Name)};
        ASSERT_NE(entry, entries.end()) << pass;
        sum += entry->LastMilliseconds;
    }
    // A string_view: C++26 no longer compares arrays, and a string literal is one.
    const auto all{std::ranges::find(entries, std::string_view{"Renderer (GPU)"}, &ProfilerEntry::Name)};
    ASSERT_NE(all, entries.end());
    EXPECT_GT(sum, 0.f);
    EXPECT_LE(sum, all->LastMilliseconds * 1.01f) << "the passes are inside it";
}

// ---------------------------------------------------------------------------------------------------------------------
// Cloths that are effects: their vertices are written there, and what is drawn and culled never comes from the CPU
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RenderPipelineTest, AClothThatFallsOnTheGpuIsDrawnWhenItComesIntoView) {
    AddAmbientLight();
    Registry.ctx().emplace<PhysicsSettings>();
    Registry.ctx().emplace<DrawnParticles>();
    Registry.ctx().emplace<PhysicsEffectsState>();
    GpuParticleSolver solver{Device(), Paths::GetSpirvDirectory()};
    PhysicsEffectsSystem effects{Registry, solver};
    ParticleMeshSystem particleMeshes{Device(), Assets->Meshes, Assets->Materials, Paths::GetSpirvDirectory()};

    // 2 m wide and tall, upright 2 m in front of the camera, which sees 2 m above and below itself there: the cloth is from 19 to 21 m
    // above it, and nothing holds it.
    const auto cloth{Registry.create()};
    TransformUtils::AddTransform(Registry, cloth, Transform{{0.f, 21.f, -2.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{1.f, 0.f, 0.f})});
    PhysicsFactory::AddCloth(Registry, cloth, {.Size = {2.f, 2.f}, .Segments = {8, 8}, .Pins = ClothPins::None});
    Registry.emplace<PhysicsEffectTag>(cloth);

    // It falls through the view in the third second, at 20 m/s: in front of the middle of it for 6 frames.
    auto framesInTheMiddle{0};
    auto firstFrame{0};
    for (int frame{1}; frame <= 180; ++frame) {
        Registry.ctx().insert_or_assign(FrameTime{.DeltaSeconds = 1.f / 60.f, .FixedSteps = 1, .FixedStepSeconds = 1.f / 60.f, .FixedStepAlpha = 1.f});
        effects.Update(Registry);
        particleMeshes.Update(Registry);
        const auto image{Render()};
        if (!IsBackground(image.Center())) {
            ++framesInTheMiddle;
            firstFrame = firstFrame == 0 ? frame : firstFrame;
            // As wide as half of the view, and not beyond.
            EXPECT_FALSE(IsBackground(image.At(ViewSize / 2 - 12, ViewSize / 2))) << "frame " << frame;
            EXPECT_TRUE(IsBackground(image.At(4, ViewSize / 2))) << "frame " << frame;
        }
        if (frame < 100 || frame > 140) {
            ASSERT_EQ(image.Count(IsBackground), ViewSize * ViewSize) << "frame " << frame << ": above the view, or below it";
        }
    }
    // Were its vertices still where the mesh was made, or its box still there for who culls, it would never be seen.
    EXPECT_GE(framesInTheMiddle, 5);
    EXPECT_LE(framesInTheMiddle, 7);
    // 19 m of free fall: 1.97 s.
    EXPECT_NEAR(firstFrame, 119, 2);
}

TEST_F(RenderPipelineTest, AClothOnTheGpuThatJumpsIntoViewIsDrawnInThatFrame) {
    AddAmbientLight();
    ParticleMeshSystem particleMeshes{Device(), Assets->Meshes, Assets->Materials, Paths::GetSpirvDirectory()};
    Registry.ctx().emplace<DrawnParticles>();
    const auto cloth{Registry.create()};
    TransformUtils::AddTransform(Registry, cloth, Transform{});
    PhysicsFactory::AddCloth(Registry, cloth, {.Size = {2.f, 2.f}, .Segments = {1, 1}, .Pins = ClothPins::None});
    Registry.emplace<EffectBody>(cloth).Particles = {.First = 0, .Count = 4};
    // A square of 2 x 2 that faces the camera, 2 m in front of it: beside the view, then in the middle of it.
    GpuBuffer positions{Device(), GpuBufferUsage::Storage};
    const auto place{[&](const float x) {
        positions.SetData(std::array{glm::vec4{x - 1.f, -1.f, -2.f, 1.f}, glm::vec4{x + 1.f, -1.f, -2.f, 1.f}, glm::vec4{x - 1.f, 1.f, -2.f, 1.f}, glm::vec4{x + 1.f, 1.f, -2.f, 1.f}});
        Registry.ctx().insert_or_assign(PhysicsEffectsState{.PositionBuffer = &positions, .PreviousPositionBuffer = &positions});
        particleMeshes.Update(Registry);
    }};
    for (int frame{0}; frame < 5; ++frame) {
        place(100.f);
        ASSERT_TRUE(IsBackground(Render().Center()));
    }
    place(0.f);
    EXPECT_FALSE(IsBackground(Render().Center())) << "nobody waits for its box to come back";
    place(100.f);
    EXPECT_TRUE(IsBackground(Render().Center()));
}
