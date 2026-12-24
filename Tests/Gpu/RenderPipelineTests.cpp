// Renders small scenes and checks the resulting pixels.

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshStore.h"
#include "Camera/CameraFactory.h"
#include "Components/Material.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"
#include "Core/Log.h"
#include "Core/Raycaster.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"
#include "Support/LogTesting.h"
#include "Support/SceneTesting.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"
#include "Support/TestDrawable.h"

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/MeshShapes.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "RenderingComponents/FramebufferStore.h"
#include "RenderingComponents/RenderShaders.h"
#include "RenderingComponents/SceneTarget.h"
#include "RenderingComponents/ViewImages.h"
#include "Core/EntityUtils.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/ModelLoader.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Core/TransformUtils.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Platform/Paths.h"
#include "Platform/Profiler.h"
#include "Resources/DrawnParticles.h"
#include "RenderingComponents/CullingCounts.h"
#include "Debug/Components/DebugView.h"
#include "Debug/Draw/DebugLines.h"
#include "Resources/FrameTime.h"
#include "Resources/ImageSettings.h"
#include "Resources/MeshCopies.h"
#include "Resources/MeshPicking.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/ViewportSizes.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Systems/ParticleMeshSystem.h"
#include "Systems/ShadowCascadeSystem.h"
#include "Systems/PhysicsEffectsSystem.h"
#include "Core/App/RenderPipeline.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <glm/gtc/color_space.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <random>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr int ViewSize{64};
constexpr glm::vec4 Red{1.f, 0.f, 0.f, 1.f};
constexpr glm::vec4 Green{0.f, 1.f, 0.f, 1.f};
constexpr glm::vec4 White{1.f};

// The light of a color that a display shows, from 0 to 1.
float LightOf(const float shown) { return glm::convertSRGBToLinear(glm::vec3{shown}).x; }

// What a pixel is for an amount of light, from 0 to 255.
float PixelOf(const float light) { return 255.f * glm::convertLinearToSRGB(glm::vec3{light}).x; }

// The main camera is at the origin, looks down -Z and has a 90 degrees FOV: at distance d it sees [-d, d] on both axes.
class RenderPipelineTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Log::Clear();

        for (const auto id : {MainView, DebugOutput}) {
            auto spec{VE::ViewImages::MakeSpec({ViewSize, ViewSize})};
            spec.ClearColor = glm::vec4{0.f, 0.f, 1.f, 1.f};
            EXPECT_EQ(Framebuffers.Add(std::make_unique<Framebuffer>(Device(), spec)), id);
        }
        for (const auto id : ShadowMaps) {
            constexpr auto size{static_cast<int32_t>(VE::Scene::ShadowMapSize)};
            const FramebufferSpec spec{.Width = size, .Height = size, .DepthFormat = GpuFormat::Depth32, .ResizableWithViewport = false};
            EXPECT_EQ(Framebuffers.Add(std::make_unique<Framebuffer>(Device(), spec)), id);
        }

        // The colors as they are computed: the curve has tests of its own.
        Registry.ctx().emplace<ImageSettings>().Curve = ToneMapping::None;

        Shaders = std::make_unique<RenderShaders>(Device(), Paths::GetSpirvDirectory());
        Assets = std::make_unique<AssetLibrary>(Registry, Device());
        Renderer = std::make_unique<RenderPipeline>(Registry, Device(), *Assets, *Shaders, Framebuffers);

        CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
        TargetEntity = AddRenderTarget(CameraEntity, MainView, RenderLayer::SceneMeshes);
        Registry.emplace<LitPassTag>(TargetEntity);
    }

    void TearDown() override {
        EXPECT_THAT(LogTesting::Messages(LogLevel::Error), testing::IsEmpty());
        GpuTest::TearDown();
    }

    entt::entity AddRenderTarget(const entt::entity viewpoint, const Handle<Framebuffer> framebuffer, const RenderLayer layer) {
        const auto entity{Registry.create()};
        auto& target{Registry.emplace<RenderTarget>(entity)};
        target.Viewpoint = viewpoint;
        target.Output = framebuffer;
        target.Layers.Add(layer);
        return entity;
    }

    TestDrawable MakeDrawable(RawMeshData&& geometry, const glm::vec4 color) {
        return {{Assets->Meshes.Add(std::move(geometry))}, {Assets->Materials.Add({.ColorDiffuse = color})}};
    }

    // A 2 x 2 quad on the XY plane facing +Z.
    TestDrawable MakeQuadMesh(const glm::vec4 color) {
        return MakeDrawable(RawMeshData{.Vertices = {{-1.f, -1.f, 0.f}, {1.f, -1.f, 0.f}, {1.f, 1.f, 0.f}, {-1.f, 1.f, 0.f}},
                                        .Indices = {0, 1, 2, 0, 2, 3},
                                        .TextureCoords = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}},
                                        .Normals = {4, glm::vec3{0.f, 0.f, 1.f}}}, color);
    }

    entt::entity AddInstance(const TestDrawable& drawable, const Transform& transform) { return drawable.AddInstance(Registry, transform); }

    entt::entity AddQuad(const glm::vec4 color, const glm::vec3 position, const float scale = 1.f) {
        return AddInstance(MakeQuadMesh(color), Transform{position, glm::quat{0.f, 0.f, 0.f, 1.f}, scale});
    }

    void Point(const entt::entity light, const glm::vec3 direction) {
        Registry.get<RelativeTransform>(light).Value.Rotation = glm::quatLookAt(glm::normalize(direction), glm::vec3{0.f, 1.f, 0.f});
        Registry.emplace_or_replace<TransformDirtyFlag>(light);
    }

    entt::entity AddDirectionalLight(const glm::vec3 direction, const glm::vec3 ambient, const glm::vec3 diffuse) {
        const auto entity{Registry.create()};
        LightFactory::AddDirectionalLight(Registry, entity);
        Point(entity, direction);
        auto& light{Registry.get<DirectionalLight>(entity)};
        light.Ambient = ambient;
        light.Diffuse = diffuse;
        return entity;
    }

    // Gives a light its shadow maps, as the engine does.
    void AddShadows(const entt::entity light) {
        for (uint32_t index{0}; index < ShadowMaps.size(); ++index) {
            RenderTargetFactory::CreateShadowMap(Registry, {.Light = light, .Index = index}, ShadowMaps[index]);
        }
    }

    void RemoveShadows() {
        const auto cascades{Registry.view<ShadowCascade>()};
        Registry.destroy(cascades.begin(), cascades.end());
    }

    // Shows the materials with their plain color.
    void AddAmbientLight() { AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{1.f}, glm::vec3{0.f}); }

    entt::entity AddPointLight(const glm::vec3 position, const glm::vec3 diffuse = glm::vec3{1.f}) {
        const auto entity{Registry.create()};
        Registry.emplace<PointLight>(entity).Diffuse = diffuse;
        Registry.emplace<WorldTransform>(entity).Value.Position = position;
        return entity;
    }

    void RenderFrame() {
        TransformSystem{}.Update(Registry);
        ShadowCascadeSystem::Update(Registry);
        Renderer->Update(Registry);
    }

    void ResizeViewport(const Handle<Framebuffer> framebuffer, const glm::ivec2 size) { Registry.ctx().emplace<ViewportSizes>().Sizes[framebuffer] = size; }

    PixelImage Render(const Handle<Framebuffer> framebuffer = MainView) {
        RenderFrame();
        return ReadPixels(Framebuffers.Get(framebuffer)->GetColorImage());
    }

    MeshPicking& Picking() { return Registry.ctx().emplace<MeshPicking>(); }

    // Requests the mesh in the center of a pixel (0, 0 is the bottom left one, as in PixelImage).
    void RequestPick(const int x, const int y) {
        constexpr glm::vec2 size{static_cast<float>(ViewSize)};
        const glm::vec2 pixelCenter{static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f};
        Picking() = {.Request = PickRequest{Registry.get<ViewTransform>(CameraEntity).Value, Registry.get<Projection>(CameraEntity).Matrix, pixelCenter / size * 2.f - 1.f, size}};
    }

    std::optional<RaycastHit> Pick(const int x, const int y) {
        RequestPick(x, y);
        Renderer->Update(Registry);
        EXPECT_FALSE(Picking().Request.has_value()) << "it is answered once";
        return Picking().Result.value().Hit;
    }

    entt::entity PickEntity(const int x, const int y) {
        const auto hit{Pick(x, y)};
        return hit ? hit->Entity : entt::entity{entt::null};
    }

    static bool IsBackground(const Pixel& pixel) { return pixel == Pixel{0, 0, 255, 255}; }

    // In the order they are added.
    static constexpr Handle<Framebuffer> MainView{0, 1};
    static constexpr Handle<Framebuffer> DebugOutput{1, 1};
    static constexpr std::array<Handle<Framebuffer>, VE::Scene::ShadowCascadeCount> ShadowMaps{{{2, 1}, {3, 1}, {4, 1}, {5, 1}}};

    entt::registry Registry{};
    FramebufferStore Framebuffers{};
    std::unique_ptr<RenderShaders> Shaders{};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<RenderPipeline> Renderer{};
    entt::entity CameraEntity{};
    entt::entity TargetEntity{};
};

}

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

TEST_F(RenderPipelineTest, AScaleOfItsOwnAlongEachAxisStretchesAMesh) {
    AddAmbientLight();
    // The view is 8 units wide and high there: 6 units by 2.
    AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -4.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, {3.f, 1.f, 5.f}});
    const auto image{Render()};
    EXPECT_EQ(image.At(10, 32), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(54, 38), (Pixel{255, 0, 0, 255}));
    EXPECT_TRUE(IsBackground(image.At(5, 32)));
    EXPECT_TRUE(IsBackground(image.At(32, 42)));
}

TEST_F(RenderPipelineTest, TheNormalsOfAStretchedMeshAreTheOnesOfItsSurface) {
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
    Assets->Materials.Update(textured.Look.Value, MaterialAsset{.TextureDiffuse = texture});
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

TEST_F(RenderPipelineTest, ACopyIsDrawnAndIsPickedAsItsOwner) {
    AddAmbientLight();
    const auto red{MakeQuadMesh(Red)};
    const auto entity{AddInstance(red, Transform{{0.f, 0.f, -8.f}})};
    const auto owner{Registry.create()};
    const std::vector<glm::vec3> places{{-2.f, 0.f, -4.f}, {2.f, 2.f, -4.f}};
    auto& copies{Registry.ctx().emplace<MeshCopies>()};
    copies.Places = places;
    copies.Groups.push_back({.Owner = owner, .Shape = red.Shape.Value, .Look = MakeQuadMesh(Green).Look.Value, .Count = 2});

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

TEST_F(RenderPipelineTest, NothingIsDrawnInTheHolesOfAMaterial) {
    AddAmbientLight();
    constexpr glm::vec4 color{1.f, 0.f, 0.f, 0.05f};
    const auto quad{MakeQuadMesh(color)};
    AddInstance(quad, Transform{{0.f, 0.f, -2.f}});
    EXPECT_EQ(Render().Center().R, 255) << "the alpha of a material without holes does not count";
    Assets->Materials.Update(quad.Look.Value, {.ColorDiffuse = color, .HasHoles = true});
    EXPECT_TRUE(IsBackground(Render().Center()));
}

TEST_F(RenderPipelineTest, AMeshCanHaveSeveralMaterials) {
    AddAmbientLight();
    const auto red{MakeQuadMesh(Red)};
    const TestDrawable green{red.Shape, {Assets->Materials.Add({.ColorDiffuse = Green})}};
    AddInstance(red, Transform{{-2.f, 0.f, -4.f}});
    const auto right{AddInstance(green, Transform{{2.f, 0.f, -4.f}})};
    auto image{Render()};
    EXPECT_EQ(image.At(16, 32), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(48, 32), (Pixel{0, 255, 0, 255}));
    // Painted.
    Registry.replace<Material>(right, red.Look);
    image = Render();
    EXPECT_EQ(image.At(48, 32), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, ChangingAMaterialChangesAllItsInstances) {
    AddAmbientLight();
    const auto quad{MakeQuadMesh(Red)};
    AddInstance(quad, Transform{{-2.f, 0.f, -4.f}});
    AddInstance(quad, Transform{{2.f, 0.f, -4.f}});
    Render();
    Assets->Materials.Update(quad.Look.Value, {.ColorDiffuse = Green});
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
    Assets->Materials.Update(sheet.Look.Value, {.ColorDiffuse = Green, .IsTwoSided = true});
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
    Assets->Materials.Update(sheet.Look.Value, {.ColorDiffuse = Green, .IsTwoSided = true});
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
    Assets->Materials.Update(textured.Look.Value, material);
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
    Assets->Materials.Update(mesh.Look.Value, material);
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
    Assets->Materials.Update(quad.Look.Value, {.TextureDiffuse = texture});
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

// ---------------------------------------------------------------------------------------------------------------------
// Shadows
// ---------------------------------------------------------------------------------------------------------------------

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
    Assets->Materials.Update(occluder.Look.Value, {.ColorDiffuse = White, .IsTwoSided = true});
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
    const RenderShaders everythingShaders{Device(), Paths::GetSpirvDirectory(), ShaderFile("CullEverything.spv")};
    RenderPipeline everythingRenderer{Registry, Device(), *Assets, everythingShaders, Framebuffers};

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
    ASSERT_GT(std::ranges::count_if(shadowMap, [](const float depth) { return depth < 1.f; }), 10000) << "the test needs something in the shadow map";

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

TEST_F(ShadowTest, LightPassesThroughTheHolesOfATexture) {
    // A texture whose left half is a hole. Of many texels: at the ends of a hole they are mixed.
    std::vector<TestAssets::Color> texels(32, TestAssets::Color{255, 255, 255, 0});
    std::ranges::fill(texels | std::views::drop(16), TestAssets::Color{255, 255, 255, 255});
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("leaf.bmp", TestAssets::MakeBmp(32, 1, texels, true)))};
    ASSERT_TRUE(Assets->Textures.Get(texture)->GetAlpha().HasHoles);
    const auto occluder{MakeQuadMesh(White)};
    AddInstance(occluder, Transform{{-5.f, 0.f, -5.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 3.f});
    const auto countShadow{[this] { return Render().Count([](const Pixel& pixel) { return pixel.R < 10; }); }};
    const auto whole{countShadow()};
    Assets->Materials.Update(occluder.Look.Value, {.TextureDiffuse = texture, .HasHoles = true});
    const auto half{countShadow()};
    EXPECT_NEAR(half, 0.5 * whole, 0.1 * whole);
}

TEST_F(ShadowTest, WhatIsBlendedCastsNoShadow) {
    const auto occluder{MakeQuadMesh(White)};
    AddInstance(occluder, Transform{{-5.f, 0.f, -5.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 1.5f});
    ASSERT_LT(Render().Center().R, 10);
    Assets->Materials.Update(occluder.Look.Value, {.ColorDiffuse = White, .IsBlended = true});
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
    // Whatever the order of the render targets: here the one of the shadow map is the last one.
    const auto camera{CameraEntity};
    RemoveShadows();
    Registry.destroy(TargetEntity);
    AddShadows(Light);
    TargetEntity = AddRenderTarget(camera, MainView, RenderLayer::SceneMeshes);
    Registry.emplace<LitPassTag>(TargetEntity);
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f);
    EXPECT_LT(Render().Center().R, 10) << "correct since the very first frame";
}

// ---------------------------------------------------------------------------------------------------------------------
// Render targets
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RenderPipelineTest, EachRenderTargetUsesItsOwnCamera) {
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f});
    AddQuad(Green, {100.f, 0.f, -2.f});
    const auto otherCamera{CameraFactory::CreateGameCamera(Registry, {100.f, 0.f, 0.f}, {.FovDegrees = 90.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 100.f}, 1.f)};
    const auto otherTarget{AddRenderTarget(otherCamera, DebugOutput, RenderLayer::SceneMeshes)};
    Registry.emplace<LitPassTag>(otherTarget);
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
    AddRenderTarget(CameraEntity, Handle<Framebuffer>{}, RenderLayer::SceneMeshes);
    AddRenderTarget(CameraEntity, Handle<Framebuffer>{9, 1}, RenderLayer::DebugLines);
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f});
    EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(RenderPipelineTest, AnEmptySceneCanBeRendered) {
    entt::registry registry{};
    const AssetLibrary assets{registry, Device()};
    RenderPipeline pipeline{registry, Device(), assets, *Shaders, Framebuffers};
    EXPECT_NO_FATAL_FAILURE(pipeline.Update(registry));
}

TEST_F(RenderPipelineTest, AllTheLayersOfATargetAreDrawnIntoIt) {
    // The scene first.
    auto& target{Registry.get<RenderTarget>(TargetEntity)};
    target.Layers.Add(RenderLayer::DebugLines);
    target.Layers.Add(RenderLayer::DebugFrustumIntersections);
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
    // A string_view: C++26 no longer compares arrays, and a string literal is one.
    EXPECT_TRUE(std::ranges::contains(entries, std::string_view{"Renderer (GPU)"}, &ProfilerEntry::Name));
}

// ---------------------------------------------------------------------------------------------------------------------
// Culling debug view
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CullingDebugViewTest : public RenderPipelineTest {
protected:
    // The render target is on the camera itself, as in DebugFramebufferPanel.
    entt::entity AddDebugCamera(const glm::vec3 position, const float fov = 90.f) {
        const auto debugCamera{CameraFactory::CreateGameCamera(Registry, position, {.FovDegrees = fov, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
        auto& target{Registry.emplace<RenderTarget>(debugCamera)};
        target.Viewpoint = debugCamera;
        target.Output = DebugOutput;
        Registry.emplace<DebugView>(debugCamera, DebugView{.ShownCullingViewpoint = CameraEntity});
        target.Layers.Add(RenderLayer::DebugFrustumIntersections);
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
    Registry.get<RenderTarget>(debugCamera).Layers.Add(RenderLayer::SceneMeshes);
    Registry.emplace<LitPassTag>(debugCamera);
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

TEST_F(CullingDebugViewTest, TheRenderTargetCanBeOnAnotherEntity) {
    AddQuad(White, {0.f, 0.f, -10.f}, 3.f);
    const auto debugCamera{CameraFactory::CreateGameCamera(Registry, {0.f, 0.f, 5.f}, {.FovDegrees = 90.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
    const auto target{AddRenderTarget(debugCamera, DebugOutput, RenderLayer::DebugFrustumIntersections)};
    Registry.emplace<DebugView>(target, DebugView{.ShownCullingViewpoint = CameraEntity});
    EXPECT_GT(Render(DebugOutput).Count(IsKeptColor), 20);
}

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
        Registry.get<RenderTarget>(TargetEntity).Layers.Add(RenderLayer::DebugLines);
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
    AddRenderTarget(CameraEntity, DebugOutput, RenderLayer::SceneMeshes);
    RequestPick(32, 32);
    EXPECT_NEAR(Render().Count(IsLine), 32, 2);
    EXPECT_EQ(Render(DebugOutput).Count(IsLine), 0);
}

TEST_F(DebugLineTest, IsDrawnInAllTheViewsBeforeItEnds) {
    AddLine();
    AddRenderTarget(CameraEntity, DebugOutput, RenderLayer::DebugLines);
    EXPECT_GT(Render().Count(IsLine), 0);
    EXPECT_GT(ReadPixels(Framebuffers.Get(DebugOutput)->GetColorImage()).Count(IsLine), 0);
}

TEST_F(DebugLineTest, EndsEvenIfNoViewShowsIt) {
    Registry.get<RenderTarget>(TargetEntity).Layers = RenderLayers::Of({RenderLayer::SceneMeshes});
    AddLine();
    Render();
    EXPECT_TRUE(Lines().Lines.empty());
}

// ---------------------------------------------------------------------------------------------------------------------
// Picking
// ---------------------------------------------------------------------------------------------------------------------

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
    Assets->Materials.Update(mesh.Look.Value, MaterialAsset{.TextureDiffuse = texture, .HasHoles = true});
    const auto leaf{AddInstance(mesh, Transform{{0.f, 0.f, -1.f}})};
    const auto behind{AddQuad(Green, {0.f, 0.f, -2.f}, 2.f)};
    AddInstance({mesh.Shape, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{1.f, 1.f, 1.f, 0.f}, .HasHoles = true})}}, Transform{{0.f, 0.f, -0.5f}});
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
    Assets->Materials.Update(mesh.Look.Value, MaterialAsset{.TextureDiffuse = texture, .HasHoles = true});
    // 32 x 32 pixels.
    AddInstance(mesh, Transform{{0.f, 0.f, -2.f}});
    const auto image{Render()};
    int opaque{0};
    int different{0};
    for (int y{0}; y < ViewSize; ++y) {
        for (int x{0}; x < ViewSize; ++x) {
            const auto pixel{image.At(x, y)};
            // At the edges of the holes only some samples of a pixel are drawn: whether it is picked can go either way.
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

TEST_F(RenderPipelineTest, TheEdgesOfTheHolesOfATextureAreSmooth) {
    AddAmbientLight();
    // Half of it is a hole, whose edge is tilted with the mesh.
    std::vector<TestAssets::Color> texels(16, TestAssets::Color{255, 0, 0, 0});
    std::ranges::fill(texels | std::views::drop(8), TestAssets::Color{255, 0, 0, 255});
    const TempDirectory directory{};
    const auto texture{Assets->Textures.Load(directory.Write("leaf.bmp", TestAssets::MakeBmp(16, 1, texels, true)))};
    const TestDrawable leaf{MakeQuadMesh(White).Shape, {Assets->Materials.Add({.TextureDiffuse = texture, .HasHoles = true})}};
    // Larger than the view: the only edge in it is the one of the hole.
    AddInstance(leaf, Transform{{0.f, 0.f, -2.f}, glm::angleAxis(glm::radians(10.f), glm::vec3{0.f, 0.f, 1.f}), 4.f});
    const auto steps{CountSteps(Render())};
    EXPECT_GT(steps[1] + steps[2] + steps[3], 20);
    EXPECT_LT(steps[1] + steps[2] + steps[3], 300) << "only at the edge";
    EXPECT_GT(steps[0], 1000);
    EXPECT_GT(steps[4], 1000);
}

TEST_F(RenderPipelineTest, TheImagesOfTheBlendedSurfacesAreMadeWhenTheyAreNeeded) {
    SceneTarget target{Device(), {ViewSize, ViewSize}, glm::vec4{0.f}};
    EXPECT_EQ(target.GetLight().GetWidth(), static_cast<uint32_t>(ViewSize));
    EXPECT_EQ(target.GetBlendedLight().GetWidth(), 1u);
    target.BindBlended();
    EXPECT_EQ(target.GetBlendedLight().GetWidth(), static_cast<uint32_t>(ViewSize));
    target.Resize({2 * ViewSize, ViewSize});
    target.BindBlended();
    EXPECT_EQ(target.GetBlendedWeight().GetWidth(), 2u * static_cast<uint32_t>(ViewSize));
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
        const TestDrawable drawable{MakeQuadMesh(White).Shape, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{color, alpha}, .IsBlended = true})}};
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
    const TestDrawable drawable{MakeQuadMesh(White).Shape, {Assets->Materials.Add({.TextureDiffuse = texture, .IsBlended = true, .Opacity = 0.5f})}};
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
