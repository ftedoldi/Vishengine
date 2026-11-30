// Renders small scenes and checks the resulting pixels.

#include "Support/GlmTesting.h"
#include "Support/LogTesting.h"
#include "Support/OpenGLTest.h"
#include "Support/SceneTesting.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Mesh.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Controllers/FramebuffersController.h"
#include "Controllers/MaterialController.h"
#include "Controllers/MeshController.h"
#include "Controllers/ShadersController.h"
#include "Core/LightFactory.h"
#include "Core/ModelLoader.h"
#include "Events/EditorEvents.h"
#include "Platform/Paths.h"
#include "Platform/Profiler.h"
#include "RenderingComponents/LineDrawer.h"
#include "Systems/CameraSystem.h"
#include "Systems/RendererSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr int ViewSize{64};
const glm::vec4 Red{1.f, 0.f, 0.f, 1.f};
const glm::vec4 Green{0.f, 1.f, 0.f, 1.f};
const glm::vec4 White{1.f};

// The main camera is at the origin, looks down -Z and has a 90 degrees FOV: at distance d it sees [-d, d] on both axes.
class RendererSystemTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        Log::Clear();

        for (const auto id : {FramebufferID::Main, FramebufferID::FrustumDebugView}) {
            FramebufferSpec spec{.Width = ViewSize, .Height = ViewSize};
            spec.ColorAttachments.push_back(AttachmentSpec{.Format = AttachmentFormat::RGB8});
            spec.DepthAttachment = AttachmentSpec{.Format = AttachmentFormat::Depth24Stencil8, .Storage = AttachmentStorage::Renderbuffer};
            spec.ClearColor = glm::vec4{0.f, 0.f, 1.f, 1.f};
            Framebuffers.AddFramebuffer(id, std::make_unique<Framebuffer>(spec));
        }
        FramebufferSpec shadowSpec{.Width = 1024, .Height = 1024};
        shadowSpec.DepthAttachment = AttachmentSpec{.Format = AttachmentFormat::Depth32F};
        shadowSpec.ResizableWithViewport = false;
        Framebuffers.AddFramebuffer(FramebufferID::Shadow, std::make_unique<Framebuffer>(shadowSpec));

        const auto shaders{Paths::GetShadersDirectory().string() + "/"};
        Shaders.AddShader(ShaderID::Standard, std::make_unique<Shader>(shaders + "vertex.glsl", shaders + "fragment.glsl"));
        Shaders.AddShader(ShaderID::Shadow, std::make_unique<Shader>(shaders + "ShadowVertex.glsl", shaders + "EmptyFrag.glsl"));
        Shaders.AddShader(ShaderID::FrustumDebug, std::make_unique<Shader>(shaders + "debug_vertex.glsl", shaders + "debug_fragment.glsl"));

        Meshes = std::make_unique<MeshController>(Registry);
        Renderer = std::make_unique<RendererSystem>(Dispatcher, &Materials, Meshes.get(), &Shaders, &Framebuffers);

        CameraEntity = SceneTesting::MakeActiveEditorCamera(Registry);
        TargetEntity = AddRenderTarget(CameraEntity, FramebufferID::Main, ShaderID::Standard, RenderLayer::SceneMeshes);
        Registry.emplace<LitPassTag>(TargetEntity);
    }

    void TearDown() override {
        EXPECT_THAT(LogTesting::Messages(LogLevel::Error), testing::IsEmpty());
        OpenGLTest::TearDown();
    }

    entt::entity AddRenderTarget(const entt::entity viewpoint, const FramebufferID framebuffer, const ShaderID shader, const RenderLayer layer) {
        const auto entity{Registry.create()};
        auto& target{Registry.emplace<RenderTarget>(entity)};
        target.Viewpoint = viewpoint;
        target.FramebufferHandle = framebuffer;
        AddPass(target, shader, layer);
        return entity;
    }

    static void AddPass(RenderTarget& target, const ShaderID shader, const RenderLayer layer) {
        RenderPass pass{.ShaderHandle = shader};
        pass.LayersMask.Layers.set(static_cast<std::size_t>(layer));
        target.Passes.push_back(pass);
    }

    // A 2 x 2 quad on the XY plane facing +Z.
    Mesh MakeQuadMesh(const glm::vec4 color) {
        const auto mesh{Meshes->CreateMesh(RawMeshData{.Vertices = {{-1.f, -1.f, 0.f}, {1.f, -1.f, 0.f}, {1.f, 1.f, 0.f}, {-1.f, 1.f, 0.f}},
                                                       .Indices = {0, 1, 2, 0, 2, 3},
                                                       .TextureCoords = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}},
                                                       .Normals = {4, glm::vec3{0.f, 0.f, 1.f}}})};
        MaterialData material{};
        material.ColorDiffuse = color;
        Materials.AddMaterial(mesh.MeshID, std::move(material));
        return mesh;
    }

    entt::entity AddInstance(const Mesh mesh, const Transform& transform, const bool isRenderable = true) {
        const auto entity{Registry.create()};
        Registry.emplace<Mesh>(entity, mesh);
        Registry.emplace<WorldTransform>(entity).Value = transform;
        if (isRenderable) {
            Registry.emplace<RenderableTag>(entity);
        }
        return entity;
    }

    entt::entity AddQuad(const glm::vec4 color, const glm::vec3 position, const float scale = 1.f, const bool isRenderable = true) {
        return AddInstance(MakeQuadMesh(color), Transform{position, glm::quat{0.f, 0.f, 0.f, 1.f}, scale}, isRenderable);
    }

    entt::entity AddDirectionalLight(const glm::vec3 direction, const glm::vec3 ambient, const glm::vec3 diffuse) {
        const auto entity{Registry.create()};
        LightFactory::AddDirectionalLight(Registry, entity);
        Registry.get<WorldTransform>(entity).Value.Rotation = glm::quatLookAt(glm::normalize(direction), glm::vec3{0.f, 1.f, 0.f});
        auto& light{Registry.get<DirectionalLight>(entity)};
        light.Ambient = ambient;
        light.Diffuse = diffuse;
        return entity;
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
        TransformSystem{}.Update(Registry, Dispatcher);
        CameraSystem{}.Update(Registry);
        Renderer->Update(Registry);
    }

    PixelImage Render(const FramebufferID framebuffer = FramebufferID::Main) {
        RenderFrame();
        return ReadTexture(Framebuffers.GetFramebuffer(framebuffer)->GetColorAttachmentID());
    }

    static bool IsBackground(const Pixel& pixel) { return pixel == Pixel{0, 0, 255, 255}; }

    entt::registry Registry{};
    entt::dispatcher Dispatcher{};
    MaterialController Materials{};
    FramebuffersController Framebuffers{};
    ShadersController Shaders{};
    std::unique_ptr<MeshController> Meshes{};
    std::unique_ptr<RendererSystem> Renderer{};
    entt::entity CameraEntity{};
    entt::entity TargetEntity{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RendererSystemTest, AnEmptySceneShowsTheBackground) {
    EXPECT_EQ(Render().Count(IsBackground), ViewSize * ViewSize);
}

TEST_F(RendererSystemTest, DrawsAMeshAtItsPosition) {
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f});
    const auto image{Render()};
    EXPECT_EQ(image.Center(), (Pixel{255, 0, 0, 255}));
    EXPECT_TRUE(IsBackground(image.At(2, 2)));
    // The quad covers half of the view on both axes.
    EXPECT_NEAR(image.Count([](const Pixel& pixel) { return pixel.R == 255; }), ViewSize * ViewSize / 4, 64);
}

TEST_F(RendererSystemTest, AppliesPositionRotationAndScale) {
    AddAmbientLight();
    // Twice as large, moved to the upper right quarter, upside down (a half turn around Z keeps it facing the camera).
    AddInstance(MakeQuadMesh(Red), Transform{{2.f, 2.f, -4.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 0.f, 1.f}), 2.f});
    const auto image{Render()};
    EXPECT_EQ(image.At(48, 48), (Pixel{255, 0, 0, 255}));
    EXPECT_TRUE(IsBackground(image.At(16, 48)));
    EXPECT_TRUE(IsBackground(image.At(48, 16)));
    EXPECT_TRUE(IsBackground(image.At(16, 16)));
}

TEST_F(RendererSystemTest, BackFacesAreNotDrawn) {
    AddAmbientLight();
    AddInstance(MakeQuadMesh(Red), Transform{{0.f, 0.f, -2.f}, glm::angleAxis(glm::radians(180.f), glm::vec3{0.f, 1.f, 0.f})});
    EXPECT_TRUE(IsBackground(Render().Center()));
}

TEST_F(RendererSystemTest, OnlyRenderableMeshesAreDrawn) {
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f}, 1.f, false);
    EXPECT_TRUE(IsBackground(Render().Center()));
}

TEST_F(RendererSystemTest, CloserMeshesHideFartherOnes) {
    AddAmbientLight();
    AddQuad(Green, {0.f, 0.f, -3.f});
    AddQuad(Red, {0.f, 0.f, -2.f}, 0.5f);
    AddQuad(White, {0.f, 0.f, -4.f});
    EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(RendererSystemTest, InstancesOfAMeshAreAllDrawn) {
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

TEST_F(RendererSystemTest, EveryMeshUsesItsOwnMaterialAndInstances) {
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

TEST_F(RendererSystemTest, TheInstanceBufferGrows) {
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

TEST_F(RendererSystemTest, TheInstanceBufferCanGrowBetweenTwoPasses) {
    AddAmbientLight();
    const auto light{AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{0.f})};
    AddRenderTarget(light, FramebufferID::Shadow, ShaderID::Shadow, RenderLayer::ShadowCasters);
    const auto mesh{MakeQuadMesh(Red)};
    AddInstance(mesh, Transform{{0.f, 0.f, -2.f}});
    // Each pass fits in the initial buffer, both together do not.
    for (int i{0}; i < 3000; ++i) {
        AddInstance(mesh, Transform{{0.f, 0.f, 100.f}});
    }
    EXPECT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(RendererSystemTest, DestroyedMeshesDisappear) {
    AddAmbientLight();
    const auto quad{AddQuad(Red, {0.f, 0.f, -2.f})};
    ASSERT_EQ(Render().Center(), (Pixel{255, 0, 0, 255}));
    Registry.destroy(quad);
    EXPECT_TRUE(IsBackground(Render().Center()));
}

// ---------------------------------------------------------------------------------------------------------------------
// Materials
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RendererSystemTest, TransparentFragmentsAreDiscarded) {
    AddAmbientLight();
    AddQuad(glm::vec4{1.f, 0.f, 0.f, 0.05f}, {0.f, 0.f, -2.f});
    EXPECT_TRUE(IsBackground(Render().Center()));
}

TEST_F(RendererSystemTest, DiffuseTexturesReplaceTheColor) {
    const TempDirectory directory{};
    const auto texture{std::make_shared<Texture>()};
    texture->Create(directory.Write("image.bmp", TestAssets::MakeBmp(1, 1, {{0, 255, 0, 255}}, true)).string());
    AddAmbientLight();
    const auto textured{MakeQuadMesh(Red)};
    MaterialData material{};
    material.ColorDiffuse = Red;
    material.TexturesDiffuse = {texture};
    Materials.UpdateMaterialData(textured.MeshID, std::move(material));
    AddInstance(textured, Transform{{-2.f, 0.f, -4.f}});
    AddQuad(Red, {2.f, 0.f, -4.f});

    const auto image{Render()};
    EXPECT_EQ(image.At(16, 32), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(48, 32), (Pixel{255, 0, 0, 255})) << "a mesh without texture must not use the one of another mesh";
}

namespace {

class ModelTextureOrientation : public RendererSystemTest {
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
        ModelLoader loader{Registry, Meshes.get(), &Materials};
        EXPECT_TRUE(loader.ImportModel(directory.Write("model.gltf", model.ToJson()).string()));
        for (const auto mesh : Registry.view<Mesh>()) {
            Registry.emplace<RenderableTag>(mesh);
        }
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
    ModelLoader loader{Registry, Meshes.get(), &Materials};
    ASSERT_TRUE(loader.ImportModel(model));
    for (const auto mesh : Registry.view<Mesh>()) {
        Registry.emplace<RenderableTag>(mesh);
    }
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

TEST_F(RendererSystemTest, WithoutLightsMeshesAreBlack) {
    AddQuad(White, {0.f, 0.f, -2.f});
    EXPECT_EQ(Render().Center(), (Pixel{0, 0, 0, 255}));
}

TEST_F(RendererSystemTest, DirectionalLightDependsOnTheAngle) {
    AddQuad(White, {0.f, 0.f, -2.f});
    const auto light{AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f})};
    EXPECT_NEAR(Render().Center().R, 255, 2) << "perpendicular";

    auto& rotation{Registry.get<WorldTransform>(light).Value.Rotation};
    rotation = glm::quatLookAt(glm::normalize(glm::vec3{1.f, 0.f, -1.f}), glm::vec3{0.f, 1.f, 0.f});
    EXPECT_NEAR(Render().Center().R, 180, 3) << "at 45 degrees";

    rotation = glm::quatLookAt(glm::vec3{0.f, 0.f, 1.f}, glm::vec3{0.f, 1.f, 0.f});
    EXPECT_EQ(Render().Center().R, 0) << "from behind";
}

TEST_F(RendererSystemTest, DirectionalLightDoesNotDependOnTheCamera) {
    AddQuad(White, {0.f, 0.f, -2.f});
    AddDirectionalLight({1.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
    // The camera moves around the quad, but keeps looking at it.
    auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
    camera.Position = {1.f, 0.f, -1.f};
    camera.Rotation = glm::quatLookAt(glm::normalize(glm::vec3{-1.f, 0.f, -1.f}), glm::vec3{0.f, 1.f, 0.f});
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    EXPECT_NEAR(Render().Center().R, 180, 3);
}

TEST_F(RendererSystemTest, AmbientLightIsAddedToTheDiffuseLight) {
    AddQuad(White, {0.f, 0.f, -2.f});
    AddDirectionalLight({0.f, 0.f, -1.f}, {0.2f, 0.f, 0.f}, {0.2f, 0.4f, 0.f});
    const auto pixel{Render().Center()};
    EXPECT_NEAR(pixel.R, 102, 2);
    EXPECT_NEAR(pixel.G, 102, 2);
    EXPECT_EQ(pixel.B, 0);
}

TEST_F(RendererSystemTest, SeveralDirectionalLightsAreAdded) {
    AddQuad(White, {0.f, 0.f, -2.f});
    AddDirectionalLight({0.f, 0.f, -1.f}, {0.f, 0.f, 0.f}, {1.f, 0.f, 0.f});
    AddDirectionalLight({0.f, 0.f, -1.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f});
    EXPECT_EQ(Render().Center(), (Pixel{255, 255, 0, 255}));
}

TEST_F(RendererSystemTest, MoreLightsThanTheShaderSupportsAreAccepted) {
    AddQuad(White, {0.f, 0.f, -2.f});
    for (int i{0}; i < 10; ++i) {
        AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.05f}, glm::vec3{0.f});
    }
    for (int i{0}; i < 40; ++i) {
        AddPointLight({0.f, 0.f, 50.f}, glm::vec3{0.f});
    }
    // Only the first 4 directional lights are used.
    EXPECT_NEAR(Render().Center().R, 51, 2);
}

TEST_F(RendererSystemTest, PointLightFadesWithTheDistance) {
    AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    AddPointLight({0.f, 0.f, -8.f});
    const auto image{Render()};
    // Attenuation at distance 2: 1 / (1 + 0.09 * 2 + 0.032 * 4).
    EXPECT_NEAR(image.Center().R, 255.f / 1.308f, 6);
    EXPECT_LT(image.At(5, 32).R, image.Center().R / 2);
}

TEST_F(RendererSystemTest, PointLightFollowsTheCameraView) {
    AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    AddPointLight({5.f, 0.f, -8.f});
    auto& camera{Registry.get<RelativeTransform>(CameraEntity).Value};
    camera.Position = {5.f, 0.f, 0.f};
    Registry.emplace_or_replace<TransformDirtyFlag>(CameraEntity);
    EXPECT_NEAR(Render().Center().R, 255.f / 1.308f, 6);
}

TEST_F(RendererSystemTest, PointLightAttenuationCanBeConfigured) {
    AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    auto& light{Registry.get<PointLight>(AddPointLight({0.f, 0.f, -8.f}))};
    light.Constant = 4.f;
    light.Linear = 0.f;
    light.Quadratic = 0.f;
    EXPECT_NEAR(Render().Center().R, 64, 2);
}

TEST_F(RendererSystemTest, SpecularHighlights) {
    const auto mesh{MakeQuadMesh(glm::vec4{0.f, 0.f, 0.f, 1.f})};
    MaterialData material{};
    material.ColorDiffuse = glm::vec4{0.f, 0.f, 0.f, 1.f};
    material.ColorSpecular = glm::vec3{1.f};
    Materials.UpdateMaterialData(mesh.MeshID, std::move(material));
    AddInstance(mesh, Transform{{0.f, 0.f, -10.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 10.f});
    const auto light{AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f})};
    Registry.get<DirectionalLight>(light).Specular = glm::vec3{1.f};
    const auto image{Render()};
    EXPECT_GT(image.Center().R, 240) << "the light is reflected straight into the camera";
    EXPECT_LT(image.At(5, 5).R, 10);
}

// ---------------------------------------------------------------------------------------------------------------------
// Shadows
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A wall at z = -10 lit from the left; the occluder at (-5, 0, -5) casts its shadow on the center of the wall.
class ShadowTest : public RendererSystemTest {
protected:
    void SetUp() override {
        RendererSystemTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        Light = AddDirectionalLight({1.f, 0.f, -1.f}, glm::vec3{0.f}, glm::vec3{1.f});
        ShadowTarget = AddRenderTarget(Light, FramebufferID::Shadow, ShaderID::Shadow, RenderLayer::ShadowCasters);
        AddQuad(White, {0.f, 0.f, -10.f}, 10.f);
    }

    static constexpr int Lit{180};

    entt::entity Light{};
    entt::entity ShadowTarget{};
};

}

TEST_F(ShadowTest, WithoutOccludersEverythingIsLit) {
    const auto image{Render()};
    EXPECT_GT(image.Count([](const Pixel& pixel) { return std::abs(pixel.R - Lit) <= 4; }), ViewSize * ViewSize * 95 / 100) << "no shadow acne";
}

TEST_F(ShadowTest, AnOccluderCastsItsShadow) {
    // Not renderable: objects outside the view of the camera cast shadows into it too.
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false);
    const auto image{Render()};
    EXPECT_LT(image.Center().R, 10);
    EXPECT_NEAR(image.At(56, 32).R, Lit, 4);
    EXPECT_NEAR(image.At(32, 56).R, Lit, 4);
}

TEST_F(ShadowTest, EveryOccluderUsesItsOwnTransform) {
    // Neither the first nor the last mesh drawn into the shadow map.
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false);
    AddQuad(White, {0.f, 0.f, 50.f}, 0.1f, false);
    const auto image{Render()};
    EXPECT_LT(image.Center().R, 10);
    EXPECT_NEAR(image.At(32, 56).R, Lit, 4);
}

TEST_F(ShadowTest, AmbientLightReachesTheShadows) {
    Registry.get<DirectionalLight>(Light).Ambient = glm::vec3{0.2f};
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false);
    EXPECT_NEAR(Render().Center().R, 51, 4);
}

TEST_F(ShadowTest, OtherLightsAreNotShadowed) {
    AddDirectionalLight({0.f, 0.f, -1.f}, glm::vec3{0.f}, {0.f, 0.5f, 0.f});
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false);
    const auto pixel{Render().Center()};
    EXPECT_LT(pixel.R, 10);
    EXPECT_NEAR(pixel.G, 127, 4);
}

TEST_F(ShadowTest, ShadowsMoveWithTheOccluder) {
    const auto occluder{AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false)};
    ASSERT_LT(Render().Center().R, 10);
    Registry.get<WorldTransform>(occluder).Value.Position = {-5.f, 5.f, -5.f};
    const auto image{Render()};
    EXPECT_NEAR(image.Center().R, Lit, 4);
    EXPECT_LT(image.At(32, 48).R, 10);
}

TEST_F(ShadowTest, OutsideTheShadowMapEverythingIsLit) {
    // The map only covers a narrow beam through the camera, which hits the wall around (10, 0, -10), and is entirely
    // covered by an occluder behind the camera.
    Registry.get<DirectionalLight>(Light).ShadowHalfExtent = 1.f;
    AddQuad(White, {-5.f, 0.f, 5.f}, 1.5f, false);
    const auto image{Render()};
    EXPECT_LT(image.At(62, 32).R, 30) << "inside the beam";
    // If the map was repeated, the shadow would continue along the row and the column.
    for (int i{2}; i < 50; ++i) {
        ASSERT_NEAR(image.At(i, 32).R, Lit, 4) << "x " << i;
    }
    EXPECT_NEAR(image.At(62, 60).R, Lit, 4);
    EXPECT_NEAR(image.At(62, 4).R, Lit, 4);
}

TEST_F(ShadowTest, DeletingTheLightIsSafe) {
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false);
    RenderFrame();
    Registry.destroy(Light);
    EXPECT_EQ(Render().Center(), (Pixel{0, 0, 0, 255}));
}

TEST_F(ShadowTest, RemovingTheLightComponentIsSafe) {
    RenderFrame();
    Registry.remove<DirectionalLight>(Light);
    EXPECT_EQ(Render().Center(), (Pixel{0, 0, 0, 255}));
}

TEST_F(ShadowTest, WithoutShadowTargetEverythingIsLit) {
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false);
    Registry.destroy(ShadowTarget);
    EXPECT_NEAR(Render().Center().R, Lit, 4);
}

TEST_F(ShadowTest, TheShadowMapIsDrawnBeforeItIsUsed) {
    // Whatever the order of the render targets: here the one of the shadow map is the last one.
    const auto camera{CameraEntity};
    Registry.destroy(ShadowTarget);
    Registry.destroy(TargetEntity);
    AddRenderTarget(Light, FramebufferID::Shadow, ShaderID::Shadow, RenderLayer::ShadowCasters);
    TargetEntity = AddRenderTarget(camera, FramebufferID::Main, ShaderID::Standard, RenderLayer::SceneMeshes);
    Registry.emplace<LitPassTag>(TargetEntity);
    AddQuad(White, {-5.f, 0.f, -5.f}, 1.5f, false);
    EXPECT_LT(Render().Center().R, 10) << "correct since the very first frame";
}

// ---------------------------------------------------------------------------------------------------------------------
// Render targets
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(RendererSystemTest, EachRenderTargetUsesItsOwnCamera) {
    AddAmbientLight();
    AddQuad(Red, {0.f, 0.f, -2.f});
    AddQuad(Green, {100.f, 0.f, -2.f});
    const auto otherCamera{CameraFactory::CreateGameCamera(Registry, {100.f, 0.f, 0.f}, 90.f, 1.f, 0.1f, 100.f, CameraType::Perspective)};
    const auto otherTarget{AddRenderTarget(otherCamera, FramebufferID::FrustumDebugView, ShaderID::Standard, RenderLayer::SceneMeshes)};
    Registry.emplace<LitPassTag>(otherTarget);
    EXPECT_EQ(Render(FramebufferID::Main).Center(), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(Render(FramebufferID::FrustumDebugView).Center(), (Pixel{0, 255, 0, 255}));
}

TEST_F(RendererSystemTest, ADeletedViewpointIsSkipped) {
    Registry.destroy(CameraEntity);
    EXPECT_NO_FATAL_FAILURE(RenderFrame());
}

TEST_F(RendererSystemTest, AViewpointWithoutProjectionIsSkipped) {
    Registry.remove<Projection>(CameraEntity);
    EXPECT_NO_FATAL_FAILURE(RenderFrame());
}

TEST_F(RendererSystemTest, ViewportResizesAreAppliedByTheNextFrame) {
    RenderFrame();
    const auto* const framebuffer{Framebuffers.GetFramebuffer(FramebufferID::Main)};
    Dispatcher.trigger<EditorEvents::ViewportResizedEvent>({FramebufferID::Main, 100, 40});
    EXPECT_EQ(TextureParameter(framebuffer->GetColorAttachmentID(), GL_TEXTURE_WIDTH), ViewSize) << "the current image is still being displayed";
    const auto image{Render()};
    EXPECT_EQ(image.Width, 100);
    EXPECT_EQ(image.Height, 40);
    EXPECT_EQ(image.Count(IsBackground), 100 * 40);
}

TEST_F(RendererSystemTest, OnlyTheLastResizeCounts) {
    Dispatcher.trigger<EditorEvents::ViewportResizedEvent>({FramebufferID::Main, 100, 40});
    Dispatcher.trigger<EditorEvents::ViewportResizedEvent>({FramebufferID::Main, 30, 20});
    EXPECT_EQ(Render().Width, 30);
}

TEST_F(RendererSystemTest, InvalidSizesAreIgnored) {
    Dispatcher.trigger<EditorEvents::ViewportResizedEvent>({FramebufferID::Main, 0, 40});
    EXPECT_EQ(Render().Width, ViewSize);
    Dispatcher.trigger<EditorEvents::ViewportResizedEvent>({FramebufferID::Main, -10, -10});
    EXPECT_EQ(Render().Width, ViewSize);
}

TEST_F(RendererSystemTest, TheShadowMapIsNeverResized) {
    Dispatcher.trigger<EditorEvents::ViewportResizedEvent>({FramebufferID::Shadow, 100, 40});
    RenderFrame();
    EXPECT_EQ(TextureParameter(Framebuffers.GetFramebuffer(FramebufferID::Shadow)->GetDepthAttachmentID(), GL_TEXTURE_WIDTH), 1024);
}

TEST_F(RendererSystemTest, GpuTimingsAreRecorded) {
    for (int frame{0}; frame < 3; ++frame) {
        RenderFrame();
        glFinish();
    }
    const auto& entries{Profiler::GetEntries()};
    EXPECT_NE(std::ranges::find(entries, "Renderer (GPU)", &Profiler::Entry::Name), entries.end());
}

// ---------------------------------------------------------------------------------------------------------------------
// Culling debug view
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CullingDebugViewTest : public RendererSystemTest {
protected:
    void SetUp() override {
        RendererSystemTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        LineDrawer::Initialize(Registry);
    }

    // The render target is on the camera itself, as in DebugFramebufferPanel.
    void AddDebugCamera(const glm::vec3 position, const float fov = 90.f) {
        const auto debugCamera{CameraFactory::CreateGameCamera(Registry, position, fov, 1.f, 0.1f, 300.f, CameraType::Perspective)};
        auto& target{Registry.emplace<RenderTarget>(debugCamera)};
        target.Viewpoint = debugCamera;
        target.FramebufferHandle = FramebufferID::FrustumDebugView;
        AddPass(target, ShaderID::FrustumDebug, RenderLayer::DebugFrustumIntersections);
    }

    static bool IsInsideColor(const Pixel& pixel) { return pixel == Pixel{255, 0, 0, 255}; }
    static bool IsOutsideColor(const Pixel& pixel) { return pixel == Pixel{0, 255, 0, 255}; }
};

}

TEST_F(CullingDebugViewTest, BoxesInsideTheEditorCameraFrustumAreRed) {
    SceneTesting::MakeBoxNode(Registry, {0.f, 0.f, -10.f}, 3.f);
    AddDebugCamera({0.f, 0.f, 5.f});
    const auto image{Render(FramebufferID::FrustumDebugView)};
    EXPECT_GT(image.Count(IsInsideColor), 20);
    EXPECT_EQ(image.Count(IsOutsideColor), 0);
}

TEST_F(CullingDebugViewTest, BoxesOutsideTheEditorCameraFrustumAreGreen) {
    SceneTesting::MakeBoxNode(Registry, {0.f, 0.f, 10.f}, 3.f);
    AddDebugCamera({0.f, 0.f, 30.f});
    const auto image{Render(FramebufferID::FrustumDebugView)};
    EXPECT_GT(image.Count(IsOutsideColor), 20);
    EXPECT_EQ(image.Count(IsInsideColor), 0);
}

TEST_F(CullingDebugViewTest, BoxesUseTheProjectionOfTheDebugCamera) {
    SceneTesting::MakeBoxNode(Registry, {0.f, 0.f, -10.f}, 1.5f);
    AddDebugCamera({0.f, 0.f, 0.f}, 45.f);// the editor camera has a 90 degrees FOV
    const auto image{Render(FramebufferID::FrustumDebugView)};
    // Where the right edge of the front face of the box (at distance 8.5) is drawn with each FOV.
    const auto isEdgeAt{[&image](const float fov) {
        const int x{static_cast<int>(32.f + 32.f * 1.5f / (8.5f * std::tan(glm::radians(fov * 0.5f))))};
        return IsInsideColor(image.At(x - 1, 32)) || IsInsideColor(image.At(x, 32)) || IsInsideColor(image.At(x + 1, 32));
    }};
    EXPECT_TRUE(isEdgeAt(45.f));
    EXPECT_FALSE(isEdgeAt(90.f));
}
