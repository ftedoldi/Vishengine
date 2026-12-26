#include "RenderPipelineTest.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Projections.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/ViewFactory.h"
#include "Core/Log.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Paths.h"
#include "Rendering/ViewImages.h"
#include "Resources/ImageSettings.h"
#include "Resources/SkySettings.h"
#include "Resources/ViewportSizes.h"
#include "Support/LogTesting.h"
#include "Support/SceneTesting.h"
#include "Systems/ShadowCascadeSystem.h"
#include "Systems/TransformSystem.h"

#include <glm/glm.hpp>
#include <glm/gtc/color_space.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gmock/gmock.h>

#include <cstdint>
#include <utility>

float LightOf(const float shown) {
    return glm::convertSRGBToLinear(glm::vec3{shown}).x;
}

float PixelOf(const float light) {
    return 255.f * glm::convertLinearToSRGB(glm::vec3{light}).x;
}

void RenderPipelineTest::SetUp() {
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

    Pipelines = std::make_unique<PipelineSet>(Device(), Paths::GetSpirvDirectory());
    Assets = std::make_unique<AssetLibrary>(Registry, Device());
    Renderer = std::make_unique<RenderPipeline>(Registry, Device(), *Assets, *Pipelines, Framebuffers);

    CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
    ViewEntity = AddView(CameraEntity, MainView, RenderLayer::SceneMeshes);
}

void RenderPipelineTest::TearDown() {
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), testing::IsEmpty());
    GpuTest::TearDown();
}

#pragma region Scene

entt::entity RenderPipelineTest::AddView(const entt::entity viewpoint, const Handle<Framebuffer> framebuffer, const RenderLayer layer) {
    const auto entity{Registry.create()};
    auto& view{Registry.emplace<View>(entity)};
    view.Viewpoint = viewpoint;
    view.Output = framebuffer;
    view.Layers.Add(layer);
    return entity;
}

TestDrawable RenderPipelineTest::MakeDrawable(RawMeshData&& geometry, const glm::vec4 color) {
    return {{Assets->Meshes.Add(std::move(geometry))}, {Assets->Materials.Add({.ColorDiffuse = color})}};
}

TestDrawable RenderPipelineTest::MakeQuadMesh(const glm::vec4 color) {
    return MakeDrawable(RawMeshData{.Vertices = {{-1.f, -1.f, 0.f}, {1.f, -1.f, 0.f}, {1.f, 1.f, 0.f}, {-1.f, 1.f, 0.f}},
                                    .Indices = {0, 1, 2, 0, 2, 3},
                                    .TextureCoords = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}},
                                    .Normals = {4, glm::vec3{0.f, 0.f, 1.f}}}, color);
}

entt::entity RenderPipelineTest::AddInstance(const TestDrawable& drawable, const Transform& transform) {
    return drawable.AddInstance(Registry, transform);
}

entt::entity RenderPipelineTest::AddQuad(const glm::vec4 color, const glm::vec3 position, const float scale) {
    return AddInstance(MakeQuadMesh(color), Transform{position, glm::quat{0.f, 0.f, 0.f, 1.f}, scale});
}

#pragma endregion

#pragma region Lights

void RenderPipelineTest::Point(const entt::entity light, const glm::vec3 direction) {
    Registry.get<RelativeTransform>(light).Value.Rotation = glm::quatLookAt(glm::normalize(direction), glm::vec3{0.f, 1.f, 0.f});
    Registry.emplace_or_replace<TransformDirtyFlag>(light);
}

entt::entity RenderPipelineTest::AddDirectionalLight(const glm::vec3 direction, const glm::vec3 diffuse) {
    const auto entity{Registry.create()};
    LightFactory::AddDirectionalLight(Registry, entity);
    Point(entity, direction);
    auto& light{Registry.get<DirectionalLight>(entity)};
    light.Diffuse = diffuse;
    light.Specular = glm::vec3{0.f};
    return entity;
}

void RenderPipelineTest::SetSky(const glm::vec3 color) {
    Registry.ctx().insert_or_assign(SkySettings{.Kind = SkyKind::Color, .Color = color});
}

void RenderPipelineTest::AddAmbientLight() {
    SetSky(glm::vec3{1.f});
}

entt::entity RenderPipelineTest::AddPointLight(const glm::vec3 position, const glm::vec3 diffuse) {
    const auto entity{Registry.create()};
    Registry.emplace<PointLight>(entity).Diffuse = diffuse;
    Registry.emplace<WorldTransform>(entity).Value.Position = position;
    return entity;
}

void RenderPipelineTest::AddShadows(const entt::entity light) {
    for (uint32_t index{0}; index < ShadowMaps.size(); ++index) {
        ViewFactory::CreateShadowMap(Registry, {.Light = light, .Index = index}, ShadowMaps[index]);
    }
}

void RenderPipelineTest::RemoveShadows() {
    const auto cascades{Registry.view<ShadowCascade>()};
    Registry.destroy(cascades.begin(), cascades.end());
}

#pragma endregion

#pragma region Drawing

void RenderPipelineTest::RenderFrame() {
    TransformSystem{}.Update(Registry);
    ShadowCascadeSystem::Update(Registry);
    Renderer->Update(Registry);
}

PixelImage RenderPipelineTest::Render(const Handle<Framebuffer> framebuffer) {
    RenderFrame();
    return ReadPixels(Framebuffers.Get(framebuffer)->GetColorImage());
}

void RenderPipelineTest::ResizeViewport(const Handle<Framebuffer> framebuffer, const glm::ivec2 size) {
    Registry.ctx().emplace<ViewportSizes>().Sizes[framebuffer] = size;
}

bool RenderPipelineTest::IsBackground(const Pixel& pixel) {
    return pixel == Pixel{0, 0, 255, 255};
}

#pragma endregion

#pragma region Picking

MeshPicking& RenderPipelineTest::Picking() {
    return Registry.ctx().emplace<MeshPicking>();
}

void RenderPipelineTest::RequestPick(const int x, const int y) {
    constexpr glm::vec2 size{static_cast<float>(ViewSize)};
    const glm::vec2 pixelCenter{static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f};
    Picking() = {.Request = PickRequest{Registry.get<ViewTransform>(CameraEntity).Value, Registry.get<Projection>(CameraEntity).Matrix, pixelCenter / size * 2.f - 1.f, size}};
}

std::optional<RaycastHit> RenderPipelineTest::Pick(const int x, const int y) {
    RequestPick(x, y);
    Renderer->Update(Registry);
    EXPECT_FALSE(Picking().Request.has_value()) << "it is answered once";
    return Picking().Result.value().Hit;
}

entt::entity RenderPipelineTest::PickEntity(const int x, const int y) {
    const auto hit{Pick(x, y)};
    return hit ? hit->Entity : entt::entity{entt::null};
}

#pragma endregion
