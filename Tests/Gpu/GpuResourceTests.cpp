// Framebuffers, buffers, meshes, textures, GPU timers and lines.

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Coordinates/ProjectionUtils.h"
#include "Coordinates/Transform.h"
#include "Core/Log.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"
#include "Support/LogTesting.h"
#include "Support/SceneTesting.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"

#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Rendering/FramebufferStore.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "AssetStores/TextureStore.h"
#include "AssetStores/Texture.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuTimer.h"
#include "Platform/Paths.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Physics/Constraints/ColoredConstraints.h"
#include "Debug/Rendering/LineDrawer.h"
#include "Debug/Rendering/ParticleLineDrawer.h"
#include "Debug/Draw/ParticleLines.h"
#include "Rendering/PipelineSet.h"
#include "Systems/TransformSystem.h"

#include <assimp/texture.h>
#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

using TestAssets::Color;

namespace {

// The block PushConstants of Tests/Shaders/SampleTexture.frag (std140).
struct SampleConstants {
    std::array<float, 4> Color{};
    float Depth{0.f};
    float Lod{0.f};
};

FramebufferSpec ColorSpec(const int width, const int height) {
    FramebufferSpec spec{};
    spec.Width = width;
    spec.Height = height;
    spec.ColorFormats.push_back(GpuFormat::RGBA8);
    spec.DepthFormat = GpuFormat::Depth32;
    return spec;
}

}

// ---------------------------------------------------------------------------------------------------------------------
// Framebuffer
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class FramebufferTest : public GpuTest {};

}

TEST_F(FramebufferTest, CreatesItsAttachments) {
    const Framebuffer framebuffer{Device(), ColorSpec(64, 32)};
    const auto& color{framebuffer.GetColorImage()};
    EXPECT_EQ(color.GetWidth(), 64u);
    EXPECT_EQ(color.GetHeight(), 32u);
    EXPECT_EQ(color.GetFormat(), GpuFormat::RGBA8);
    EXPECT_EQ(framebuffer.GetDepthImage().GetWidth(), 64u);
    EXPECT_EQ(framebuffer.GetDepthImage().GetFormat(), GpuFormat::Depth32);
}

TEST_F(FramebufferTest, BindMakesItCurrentAndClearsIt) {
    auto spec{ColorSpec(16, 8)};
    spec.ClearColor = glm::vec4{1.f, 0.f, 1.f, 1.f};
    const Framebuffer framebuffer{Device(), spec};

    framebuffer.Bind();

    const auto image{ReadPixels(framebuffer.GetColorImage())};
    EXPECT_EQ(image.Count([](const Pixel& pixel) { return pixel == Pixel{255, 0, 255, 255}; }), 16 * 8);
}

TEST_F(FramebufferTest, BindClearsTheDepth) {
    FramebufferSpec spec{.Width = 4, .Height = 4};
    spec.DepthFormat = GpuFormat::Depth32;
    const Framebuffer framebuffer{Device(), spec};
    framebuffer.Bind();
    EXPECT_THAT(ReadDepths(framebuffer.GetDepthImage()), testing::Each(VE::DepthRange::FarthestDepth));
}

TEST_F(FramebufferTest, DepthOnlyFramebuffersCanBeBound) {
    FramebufferSpec spec{.Width = 128, .Height = 128};
    spec.DepthFormat = GpuFormat::Depth32;
    const Framebuffer framebuffer{Device(), spec};
    framebuffer.Bind();
    EXPECT_EQ(framebuffer.GetDepthImage().GetFormat(), GpuFormat::Depth32);
    EXPECT_EQ(framebuffer.GetDepthImage().GetWidth(), 128u);
}

TEST_F(FramebufferTest, SupportsSeveralColorAttachments) {
    auto spec{ColorSpec(8, 8)};
    spec.ColorFormats.push_back(GpuFormat::RGBA8);
    spec.ColorFormats.push_back(GpuFormat::RGBA8);
    const Framebuffer framebuffer{Device(), spec};
    EXPECT_NE(framebuffer.GetColorImage(0).GetHandle(), framebuffer.GetColorImage(1).GetHandle());
    EXPECT_NE(framebuffer.GetColorImage(1).GetHandle(), framebuffer.GetColorImage(2).GetHandle());
    EXPECT_EQ(framebuffer.GetColorImage(1).GetFormat(), GpuFormat::RGBA8);
    framebuffer.Bind();
}

TEST_F(FramebufferTest, CanBeWithoutDepth) {
    auto spec{ColorSpec(8, 8)};
    spec.ClearColor = glm::vec4{0.f, 1.f, 0.f, 1.f};
    spec.DepthFormat.reset();
    const Framebuffer framebuffer{Device(), spec};
    framebuffer.Bind();
    EXPECT_EQ(ReadPixels(framebuffer.GetColorImage()).Center(), (Pixel{0, 255, 0, 255}));
}

TEST_F(FramebufferTest, ResizeRecreatesTheAttachments) {
    Framebuffer framebuffer{Device(), ColorSpec(16, 16)};
    framebuffer.Resize(100, 50);
    EXPECT_EQ(framebuffer.GetColorImage().GetWidth(), 100u);
    EXPECT_EQ(framebuffer.GetColorImage().GetHeight(), 50u);
    EXPECT_EQ(framebuffer.GetDepthImage().GetWidth(), 100u);
    framebuffer.Bind();
    EXPECT_EQ(ReadPixels(framebuffer.GetColorImage()).Width, 100);
}

TEST_F(FramebufferTest, ResizeToAnEmptySizeIsIgnored) {
    Framebuffer framebuffer{Device(), ColorSpec(16, 16)};
    framebuffer.Resize(0, 50);
    framebuffer.Resize(50, 0);
    EXPECT_EQ(framebuffer.GetColorImage().GetWidth(), 16u);
}

TEST_F(FramebufferTest, FixedSizeFramebuffersAreNotResized) {
    auto spec{ColorSpec(16, 16)};
    spec.ResizableWithViewport = false;
    Framebuffer framebuffer{Device(), spec};
    framebuffer.Resize(100, 50);
    EXPECT_EQ(framebuffer.GetColorImage().GetWidth(), 16u);
}

TEST_F(FramebufferTest, TheImagesAreFreedWhenTheGpuIsDoneWithThem) {
    auto framebuffer{std::make_unique<Framebuffer>(Device(), ColorSpec(16, 16))};
    framebuffer->Bind();
    // Drawn on, and gone before the GPU has run what was asked: nothing is freed under its feet.
    EXPECT_NO_FATAL_FAILURE(framebuffer.reset());
    Device().FlushAndWait();
}

TEST_F(FramebufferTest, TheStoreResizesOnlyTheRequestedFramebuffer) {
    FramebufferStore store{};
    const auto a{store.Add(std::make_unique<Framebuffer>(Device(), ColorSpec(16, 16)))};
    const auto b{store.Add(std::make_unique<Framebuffer>(Device(), ColorSpec(16, 16)))};
    store.Resize(a, 40, 20);
    EXPECT_EQ(store.Get(a)->GetColorImage().GetWidth(), 40u);
    EXPECT_EQ(store.Get(b)->GetColorImage().GetWidth(), 16u);
}

TEST_F(FramebufferTest, TheStoreIgnoresUnknownFramebuffers) {
    FramebufferStore store{};
    EXPECT_NO_FATAL_FAILURE(store.Resize(Handle<Framebuffer>{}, 10, 10));
    EXPECT_EQ(store.Get(Handle<Framebuffer>{4, 1}), nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// MeshStore
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class MeshStoreTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Meshes = std::make_unique<MeshStore>(Registry, Device());
    }

    static RawMeshData Triangle() {
        return RawMeshData{.Vertices = {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}},
                           .Indices = {0, 1, 2},
                           .TextureCoords = {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}},
                           .Normals = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}}};
    }

    entt::entity MakeEntity(const Handle<MeshAsset> mesh) {
        const auto entity{Registry.create()};
        Registry.emplace<Mesh>(entity, mesh);
        return entity;
    }

    entt::registry Registry{};
    std::unique_ptr<MeshStore> Meshes{};
};

}

TEST_F(MeshStoreTest, EveryMeshHasItsOwnIdAndGeometry) {
    const auto a{Meshes->Add(Triangle())};
    const auto b{Meshes->Add(Triangle())};
    EXPECT_NE(a, b);
    EXPECT_NE(Meshes->Get(a)->BaseVertex, Meshes->Get(b)->BaseVertex);
    EXPECT_NE(Meshes->Get(a)->FirstIndex, Meshes->Get(b)->FirstIndex);
}

TEST_F(MeshStoreTest, UploadsTheGeometry) {
    // Not the first one: it is in the middle of the shared buffers.
    Meshes->Add(Triangle());
    auto expected{Triangle()};
    expected.Vertices[1] = {7.f, 8.f, 9.f};
    expected.TextureCoords[2] = {0.25f, 0.75f};
    expected.Normals[0] = {1.f, 0.f, 0.f};
    expected.Indices = {2, 1, 0};
    const auto mesh{Meshes->Add(RawMeshData{expected})};
    Meshes->Add(Triangle());

    const auto geometry{Meshes->Read(mesh)};
    EXPECT_EQ(geometry.Vertices, expected.Vertices);
    EXPECT_EQ(geometry.TextureCoords, expected.TextureCoords);
    EXPECT_EQ(geometry.Normals, expected.Normals);
    EXPECT_EQ(geometry.Indices, expected.Indices);
}

TEST_F(MeshStoreTest, ComputesTheBounds) {
    auto geometry{Triangle()};
    geometry.Vertices = {{-1.f, 2.f, 3.f}, {4.f, -5.f, 6.f}, {7.f, 8.f, -9.f}};
    const auto mesh{Meshes->Add(std::move(geometry))};
    const auto& bounds{Meshes->Get(mesh)->Bounds};
    EXPECT_VEC3_NEAR(bounds.Min, glm::vec3(-1.f, -5.f, -9.f), 0.f);
    EXPECT_VEC3_NEAR(bounds.Max, glm::vec3(7.f, 8.f, 6.f), 0.f);
}

TEST_F(MeshStoreTest, UpdateMovesTheVerticesOfAMeshOnly) {
    const auto before{Meshes->Add(Triangle())};
    const auto mesh{Meshes->Add(Triangle())};
    const auto after{Meshes->Add(Triangle())};
    const std::vector<glm::vec3> vertices{{-1.f, 2.f, 3.f}, {4.f, -5.f, 6.f}, {7.f, 8.f, -9.f}};
    const std::vector<glm::vec3> normals{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, -1.f, 0.f}};
    Meshes->Update(mesh, vertices, normals);

    const auto geometry{Meshes->Read(mesh)};
    EXPECT_EQ(geometry.Vertices, vertices);
    EXPECT_EQ(geometry.Normals, normals);
    EXPECT_EQ(geometry.TextureCoords, Triangle().TextureCoords);
    EXPECT_EQ(geometry.Indices, Triangle().Indices);
    for (const auto neighbor : {before, after}) {
        EXPECT_EQ(Meshes->Read(neighbor).Vertices, Triangle().Vertices);
        EXPECT_EQ(Meshes->Read(neighbor).Normals, Triangle().Normals);
    }
    // The bounds follow, here and on the GPU.
    EXPECT_VEC3_NEAR(Meshes->Get(mesh)->Bounds.Min, glm::vec3(-1.f, -5.f, -9.f), 0.f);
    EXPECT_VEC3_NEAR(Meshes->Get(mesh)->Bounds.Max, glm::vec3(7.f, 8.f, 6.f), 0.f);
    std::vector<VE::Mesh::BoundsData> bounds(3);
    Meshes->GetBoundsBuffer().Read(0, bounds);
    EXPECT_EQ(bounds[mesh.Index].Min, glm::vec4(-1.f, -5.f, -9.f, 0.f));
    EXPECT_EQ(bounds[mesh.Index].Max, glm::vec4(7.f, 8.f, 6.f, 0.f));
    EXPECT_EQ(bounds[after.Index].Max, glm::vec4(1.f, 1.f, 0.f, 0.f));
    EXPECT_VEC3_NEAR(Meshes->Get(before)->Bounds.Max, glm::vec3(1.f, 1.f, 0.f), 0.f);
}

TEST_F(MeshStoreTest, TheBuffersGrowWithoutLosingGeometry) {
    const auto makeLarge{[](const int seed) {
        RawMeshData geometry{};
        for (int i{0}; i < 30000; ++i) {
            geometry.Vertices.emplace_back(static_cast<float>(i), static_cast<float>(seed), 0.f);
            geometry.TextureCoords.emplace_back(static_cast<float>(seed), static_cast<float>(i));
            geometry.Normals.emplace_back(0.f, static_cast<float>(i), static_cast<float>(seed));
        }
        for (uint32_t i{0}; i < 120000; ++i) {
            geometry.Indices.push_back((i * 7 + static_cast<uint32_t>(seed)) % 30000);
        }
        return geometry;
    }};
    std::vector<Handle<MeshAsset>> meshes{};
    for (int i{0}; i < 12; ++i) {
        meshes.push_back(Meshes->Add(makeLarge(i)));
    }
    EXPECT_GE(Meshes->GetVertexRanges().GetCapacity(), 360000u);
    for (int i{0}; i < 12; ++i) {
        const auto expected{makeLarge(i)};
        const auto geometry{Meshes->Read(meshes[static_cast<std::size_t>(i)])};
        EXPECT_TRUE(geometry.Vertices == expected.Vertices) << i;
        EXPECT_TRUE(geometry.TextureCoords == expected.TextureCoords) << i;
        EXPECT_TRUE(geometry.Normals == expected.Normals) << i;
        EXPECT_TRUE(geometry.Indices == expected.Indices) << i;
    }
}

TEST_F(MeshStoreTest, TheMeshIsReleasedWithItsEntity) {
    const auto mesh{Meshes->Add(Triangle())};
    const auto entity{MakeEntity(mesh)};
    const auto freeVertices{Meshes->GetVertexRanges().GetFreeSize()};
    const auto freeIndices{Meshes->GetIndexRanges().GetFreeSize()};

    Registry.destroy(entity);

    EXPECT_EQ(Meshes->Get(mesh), nullptr);
    EXPECT_EQ(Meshes->GetVertexRanges().GetFreeSize(), freeVertices + 3);
    EXPECT_EQ(Meshes->GetIndexRanges().GetFreeSize(), freeIndices + 3);
}

TEST_F(MeshStoreTest, TheSpaceOfReleasedMeshesIsReused) {
    Registry.destroy(MakeEntity(Meshes->Add(Triangle())));
    const auto capacity{Meshes->GetVertexRanges().GetCapacity()};
    const auto freeVertices{Meshes->GetVertexRanges().GetFreeSize()};
    for (int i{0}; i < 1000; ++i) {
        RawMeshData large{};
        large.Vertices.resize(1000);
        large.TextureCoords.resize(1000);
        large.Normals.resize(1000);
        large.Indices = {0, 1, 2};
        Registry.destroy(MakeEntity(Meshes->Add(std::move(large))));
    }
    EXPECT_EQ(Meshes->GetVertexRanges().GetCapacity(), capacity);
    EXPECT_EQ(Meshes->GetVertexRanges().GetFreeSize(), freeVertices);
}

TEST_F(MeshStoreTest, ASharedMeshIsReleasedWithItsLastEntity) {
    const auto mesh{Meshes->Add(Triangle())};
    const auto first{MakeEntity(mesh)};
    const auto second{MakeEntity(mesh)};

    Registry.destroy(first);
    EXPECT_NE(Meshes->Get(mesh), nullptr);
    Registry.remove<Mesh>(second);
    EXPECT_EQ(Meshes->Get(mesh), nullptr);
}

TEST_F(MeshStoreTest, ReleasingAMeshDoesNotAffectTheOthers) {
    const auto released{Meshes->Add(Triangle())};
    const auto kept{Meshes->Add(Triangle())};
    const auto entity{MakeEntity(released)};
    MakeEntity(kept);
    Registry.destroy(entity);
    EXPECT_EQ(Meshes->Read(kept).Vertices, Triangle().Vertices);
}

TEST_F(MeshStoreTest, AHandleToAReleasedMeshIsRecognized) {
    const auto first{Meshes->Add(Triangle())};
    Registry.destroy(MakeEntity(first));
    const auto second{Meshes->Add(Triangle())};
    EXPECT_EQ(second.Index, first.Index) << "the indices stay small";
    EXPECT_EQ(Meshes->Get(first), nullptr);
    EXPECT_NE(Meshes->Get(second), nullptr);
}

TEST_F(MeshStoreTest, ReplacedMeshesAreReleased) {
    const auto first{Meshes->Add(Triangle())};
    const auto second{Meshes->Add(Triangle())};
    const auto entity{MakeEntity(first)};
    const auto freeVertices{Meshes->GetVertexRanges().GetFreeSize()};
    Registry.replace<Mesh>(entity, second);
    EXPECT_EQ(Meshes->Get(first), nullptr);
    EXPECT_NE(Meshes->Get(second), nullptr);
    EXPECT_EQ(Meshes->GetVertexRanges().GetFreeSize(), freeVertices + 3);
}

TEST_F(MeshStoreTest, StopsListeningToTheRegistryWhenDestroyed) {
    const auto entity{MakeEntity(Meshes->Add(Triangle()))};
    Meshes.reset();
    EXPECT_NO_FATAL_FAILURE(Registry.destroy(entity));
}

TEST_F(MeshStoreTest, ReleasesTheBuffersWhenDestroyed) {
    MakeEntity(Meshes->Add(Triangle()));
    ASSERT_TRUE(Meshes->GetPositionBuffer().HasStorage());
    // The GPU may still use them: they are freed when it is done.
    EXPECT_NO_FATAL_FAILURE(Meshes.reset());
    Device().FlushAndWait();
}

// ---------------------------------------------------------------------------------------------------------------------
// GpuBuffer
// ---------------------------------------------------------------------------------------------------------------------

class GpuBufferTest : public GpuTest {};

TEST_F(GpuBufferTest, MadeWithoutBytesItHoldsNoStorage) {
    const GpuBuffer buffer{Device(), GpuBufferUsage::Storage};
    EXPECT_FALSE(buffer.HasStorage());
    EXPECT_EQ(buffer.GetHandle(), VkBuffer{});
    EXPECT_EQ(buffer.GetBytes(), 0u);
}

TEST_F(GpuBufferTest, MoveTransfersTheOwnership) {
    auto source{MakeWords(std::array<uint32_t, 3>{1, 2, 3})};
    const auto handle{source.GetHandle()};
    GpuBuffer moved{std::move(source)};
    EXPECT_EQ(moved.GetHandle(), handle);
    // What is left in the moved one is what is tested.
    EXPECT_EQ(source.GetHandle(), VkBuffer{});  // NOLINT(bugprone-use-after-move)

    auto target{MakeWords(std::array<uint32_t, 1>{9})};
    target = std::move(moved);
    EXPECT_EQ(target.GetHandle(), handle);
    EXPECT_THAT(ReadWords(target, 3), testing::ElementsAre(1u, 2u, 3u));
}

// ---------------------------------------------------------------------------------------------------------------------
// Texture
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr Color Red{255, 0, 0, 255};
constexpr Color Green{0, 255, 0, 255};
constexpr Color Blue{0, 0, 255, 255};
constexpr Color White{255, 255, 255, 255};

class TextureTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        Log::Clear();
    }

    PixelImage Load(const std::string& content) {
        const auto texture{Texture::FromFile(Device(), Directory.Write("image", content))};
        return texture ? ReadPixelsFromTop(texture->GetImage()) : PixelImage{};
    }

    // The bytes of an image of one channel of 8 bits, the rows from the top one.
    static std::vector<uint8_t> ReadGrays(const GpuImage& image) {
        std::vector<uint8_t> grays(static_cast<std::size_t>(image.GetWidth()) * image.GetHeight());
        Device().GetCommands().ReadImage(image, 0, 0, image.GetWidth(), image.GetHeight(), std::as_writable_bytes(std::span{grays}));
        return grays;
    }

    // A texture of the file with the content, which is valid.
    Texture MakeTexture(const std::string& content, const std::string& name = "image", const TextureContent texels = TextureContent::Color) {
        return Texture::FromFile(Device(), Directory.Write(name, content), texels).value();
    }

    // What a shader that samples the texture where the materials have it gives to a pixel.
    static Pixel Sample(const Texture& texture) {
        auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Fullscreen.vert.spv"), ShaderFile("SampleTexture.frag.spv"), {.ColorFormats = {GpuFormat::RGBA8}})};
        const GpuImage target{Device(), {.Width = 1, .Height = 1, .Format = GpuFormat::RGBA8, .MipLevels = 1, .Usage = GpuImageUsage::ColorAttachment | GpuImageUsage::Sampled}};
        auto& commands{Device().GetCommands()};
        const std::array targets{&target};
        commands.SetRenderTarget(targets, nullptr);
        commands.ClearRenderTarget({.Color = glm::vec4{0.f, 0.f, 0.f, 1.f}});
        commands.Use(pipeline);
        texture.Bind(commands, VE::Bindings::TextureDiffuseBinding);
        commands.SetPushConstants(SampleConstants{});
        commands.Draw(3);
        return ReadPixelsFromTop(target).Center();
    }

    // An image file stored inside a model.
    static std::unique_ptr<aiTexture> MakeEmbedded(const std::string& content) {
        auto texture{std::make_unique<aiTexture>()};
        texture->pcData = new aiTexel[(content.size() + sizeof(aiTexel) - 1) / sizeof(aiTexel)];
        std::memcpy(texture->pcData, content.data(), content.size());
        texture->mWidth = static_cast<unsigned>(content.size());
        texture->mHeight = 0;
        return texture;
    }

    TempDirectory Directory{};
};

}

TEST_F(TextureTest, LoadsAnRgbaImage) {
    const auto image{Load(TestAssets::MakeBmp(4, 1, {Red, Green, Blue, Color{10, 20, 30, 40}}, true))};
    EXPECT_EQ(image.Width, 4);
    EXPECT_EQ(image.Height, 1);
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(1, 0), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(2, 0), (Pixel{0, 0, 255, 255}));
    EXPECT_EQ(image.At(3, 0), (Pixel{10, 20, 30, 40}));
}

TEST_F(TextureTest, LoadsAnRgbImage) {
    const auto image{Load(TestAssets::MakeBmp(4, 1, {Red, Green, Blue, White}, false))};
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(1, 0), (Pixel{0, 255, 0, 255}));
    EXPECT_EQ(image.At(2, 0), (Pixel{0, 0, 255, 255}));
    EXPECT_EQ(image.At(3, 0), (Pixel{255, 255, 255, 255}));
}

TEST_F(TextureTest, AGrayscaleImageOfColorsIsGray) {
    const auto image{Load(TestAssets::MakeGrayscale(4, 1, {0, 100, 200, 255}))};
    EXPECT_EQ(image.At(1, 0), (Pixel{100, 100, 100, 255}));
    EXPECT_EQ(image.At(3, 0), (Pixel{255, 255, 255, 255}));
}

TEST_F(TextureTest, TheShadersReadColorsAsLightAndDataAsTheyAre) {
    const auto gray{TestAssets::MakeBmp(1, 1, {Color{128, 128, 128, 128}}, true)};
    const auto color{Sample(MakeTexture(gray))};
    // A gray half way to white is a fifth of its light: ((128 / 255 + 0.055) / 1.055) ^ 2.4.
    EXPECT_NEAR(color.R, 55, 1);
    EXPECT_NEAR(color.A, 128, 1) << "the alpha is not a color";
    EXPECT_NEAR(Sample(MakeTexture(gray, "data", TextureContent::Data)).R, 128, 1);
}

TEST_F(TextureTest, LoadsAGrayscaleImage) {
    const auto texture{MakeTexture(TestAssets::MakeGrayscale(4, 1, {0, 100, 200, 255}), "image", TextureContent::Data)};
    EXPECT_EQ(texture.GetImage().GetFormat(), GpuFormat::R8) << "one channel";
    const auto gray{ReadGrays(texture.GetImage())};
    EXPECT_EQ(gray[1], 100);
    EXPECT_EQ(gray[3], 255);
}

TEST_F(TextureTest, UsesMipmapFiltering) {
    const auto texture{MakeTexture(TestAssets::MakeBmp(2, 2, {Red, Red, Red, Red}, true))};
    EXPECT_EQ(texture.GetSampler(), Device().GetSampler({.MinFilter = TextureFilter::Linear,
                                                         .MagFilter = TextureFilter::Linear,
                                                         .MipmapFilter = TextureFilter::Linear,
                                                         .WrapU = TextureWrap::Repeat,
                                                         .WrapV = TextureWrap::Repeat,
                                                         .UsesMipmaps = true}));
}

TEST_F(TextureTest, MissingFilesAreReported) {
    const auto texture{Texture::FromFile(Device(), Directory.Path() / "missing.png")};
    ASSERT_FALSE(texture.has_value());
    EXPECT_THAT(texture.error(), testing::AllOf(testing::HasSubstr("Failed to load a texture"), testing::HasSubstr("missing.png")));
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Error).empty()) << "whoever asked for the texture decides what to do with the failure";
}

TEST_F(TextureTest, CorruptedFilesAreReported) {
    const auto texture{Texture::FromFile(Device(), Directory.Write("image", "this is not an image"))};
    ASSERT_FALSE(texture.has_value());
    EXPECT_THAT(texture.error(), testing::HasSubstr("Failed to load a texture"));
}

TEST_F(TextureTest, LoadsAnEmbeddedImage) {
    const auto embedded{MakeEmbedded(TestAssets::MakeBmp(1, 2, {Red, Blue}, true))};
    const auto texture{Texture::FromEmbedded(Device(), embedded.get()).value()};
    const auto image{ReadPixelsFromTop(texture.GetImage())};
    // Embedded images are not flipped: row 0 is the top one.
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(0, 1), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, CorruptedEmbeddedImagesAreReported) {
    const auto embedded{MakeEmbedded("this is not an image")};
    const auto texture{Texture::FromEmbedded(Device(), embedded.get())};
    ASSERT_FALSE(texture.has_value());
    EXPECT_THAT(texture.error(), testing::HasSubstr("Failed to load an embedded texture"));
}

TEST_F(TextureTest, BindsToTheRequestedNumber) {
    EXPECT_EQ(Sample(MakeTexture(TestAssets::MakeBmp(1, 1, {Red}, true))), (Pixel{255, 0, 0, 255}));
}

TEST_F(TextureTest, AnEmptyTextureBindsNothing) {
    const Texture texture{};
    EXPECT_TRUE(texture.IsEmpty());
    EXPECT_NO_FATAL_FAILURE(texture.Bind(Device().GetCommands(), VE::Bindings::TextureDiffuseBinding));
}

TEST_F(TextureTest, MoveTransfersTheOwnership) {
    auto source{MakeTexture(TestAssets::MakeBmp(1, 1, {Red}, true), "source")};
    const auto handle{source.GetImage().GetHandle()};

    Texture moved{std::move(source)};
    EXPECT_EQ(moved.GetImage().GetHandle(), handle);
    // What is left in the moved one is what is tested.
    EXPECT_TRUE(source.IsEmpty());  // NOLINT(bugprone-use-after-move)

    auto target{MakeTexture(TestAssets::MakeBmp(1, 1, {Blue}, true), "target")};
    target = std::move(moved);
    EXPECT_EQ(target.GetImage().GetHandle(), handle);
    EXPECT_EQ(ReadPixelsFromTop(target.GetImage()).Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(TextureTest, LoadsRgbImagesOfAnyWidth) {
    const auto image{Load(TestAssets::MakeBmp(3, 2, {Red, Green, Blue, Red, Green, Blue}, false))};
    for (const int y : {0, 1}) {
        EXPECT_EQ(image.At(0, y), (Pixel{255, 0, 0, 255})) << "row " << y;
        EXPECT_EQ(image.At(1, y), (Pixel{0, 255, 0, 255})) << "row " << y;
        EXPECT_EQ(image.At(2, y), (Pixel{0, 0, 255, 255})) << "row " << y;
    }
}

TEST_F(TextureTest, LoadsUncompressedEmbeddedTextures) {
    aiTexture embedded{};
    embedded.mWidth = 2;
    embedded.mHeight = 1;
    embedded.pcData = new aiTexel[2];
    embedded.pcData[0] = aiTexel{.b = 0, .g = 0, .r = 255, .a = 255};
    embedded.pcData[1] = aiTexel{.b = 255, .g = 0, .r = 0, .a = 255};
    const auto texture{Texture::FromEmbedded(Device(), &embedded).value()};
    ASSERT_FALSE(texture.IsEmpty());
    const auto image{ReadPixelsFromTop(texture.GetImage())};
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(1, 0), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, LoadsGrayscaleImagesOfAnyWidth) {
    const auto texture{MakeTexture(TestAssets::MakeGrayscale(3, 2, {10, 20, 30, 10, 20, 30}), "image", TextureContent::Data)};
    const auto gray{ReadGrays(texture.GetImage())};
    for (const std::size_t y : {0uz, 1uz}) {
        EXPECT_EQ(gray[y * 3], 10) << "row " << y;
        EXPECT_EQ(gray[y * 3 + 2], 30) << "row " << y;
    }
}

TEST_F(TextureTest, TheFirstRowIsTheTopOfTheImage) {
    const auto image{Load(TestAssets::MakeBmp(1, 2, {Red, Blue}, true))};
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(0, 1), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, AssigningReplacesTheImage) {
    auto texture{MakeTexture(TestAssets::MakeBmp(1, 1, {Red}, true), "first")};
    texture = MakeTexture(TestAssets::MakeBmp(1, 1, {Blue}, true), "second");
    EXPECT_EQ(ReadPixelsFromTop(texture.GetImage()).Center(), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, LoadsFilesWithUnicodeNames) {
    const auto texture{Texture::FromFile(Device(), Directory.Write(std::filesystem::path{u8"citt\u00E0 \u30E2\u30C7\u30EB.bmp"}, TestAssets::MakeBmp(1, 1, {Red}, true))).value()};
    ASSERT_FALSE(texture.IsEmpty());
    EXPECT_EQ(ReadPixelsFromTop(texture.GetImage()).Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(TextureTest, HasMipmaps) {
    const auto levelsOf{[this](const int width, const int height) {
        const auto texture{MakeTexture(TestAssets::MakeBmp(width, height, std::vector(static_cast<std::size_t>(width * height), Red), true))};
        return texture.GetImage().GetMipLevels();
    }};
    EXPECT_EQ(levelsOf(1, 1), 1u);
    EXPECT_EQ(levelsOf(4, 4), 3u);
    EXPECT_EQ(levelsOf(5, 2), 3u);
    EXPECT_EQ(levelsOf(2, 16), 5u);
}

// ---------------------------------------------------------------------------------------------------------------------
// GpuTimer
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class GpuTimerTest : public GpuTest {};

}

TEST_F(GpuTimerTest, HasNoResultAtFirst) {
    const GpuTimer timer{Device()};
    EXPECT_FALSE(timer.GetLatestMilliseconds().has_value());
}

TEST_F(GpuTimerTest, ReturnsAResultOnceTheGpuIsDone) {
    GpuTimer timer{Device()};
    const auto buffer{MakeWords(std::array<uint32_t, 16>{})};
    timer.Begin();
    Device().GetCommands().Clear(buffer, 0, buffer.GetBytes(), 1);
    timer.End();
    EXPECT_FALSE(timer.GetLatestMilliseconds().has_value()) << "results are collected by the next Begin()";
    Device().FlushAndWait();
    timer.Begin();
    timer.End();
    ASSERT_TRUE(timer.GetLatestMilliseconds().has_value());
    EXPECT_GE(*timer.GetLatestMilliseconds(), 0.f);
    EXPECT_LT(*timer.GetLatestMilliseconds(), 10000.f);
}

TEST_F(GpuTimerTest, CanBeUsedForManyFramesWithoutWaiting) {
    GpuTimer timer{Device()};
    for (int i{0}; i < 100; ++i) {
        timer.Begin();
        timer.End();
        Device().Submit();
    }
    // Nothing was waited for: the validation layer has nothing to say, and the test ends with the GPU done.
    Device().FlushAndWait();
}

TEST_F(FramebufferTest, CanBePresentedToTheWindow) {
    auto spec{ColorSpec(64, 64)};
    spec.ClearColor = glm::vec4{0.f, 1.f, 0.f, 1.f};
    const Framebuffer framebuffer{Device(), spec};
    framebuffer.Bind();
    // An image the size of a window, as the swapchain makes them.
    const GpuImage window{Device(), {.Width = 320, .Height = 240, .Format = GpuFormat::BGRA8, .MipLevels = 1, .Usage = GpuImageUsage::ColorAttachment}};
    framebuffer.PresentToWindow(window);
    const auto pixel{ReadPixelsFromTop(window).At(160, 120)};
    // In the order of the format of the window: blue, green, red.
    EXPECT_EQ(pixel.G, 255);
    EXPECT_EQ(pixel.R, 0);
    EXPECT_EQ(pixel.B, 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// TextureStore
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class TextureStoreTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Textures = std::make_unique<TextureStore>(Device());
    }

    std::filesystem::path WriteImage(const std::string& name) { return Directory.Write(name, TestAssets::MakeBmp(1, 1, {{255, 0, 0, 255}}, true)); }

    TempDirectory Directory{};
    std::unique_ptr<TextureStore> Textures{};
};

}

TEST_F(TextureStoreTest, AFileIsLoadedOnce) {
    const auto path{WriteImage("image.bmp")};
    const auto texture{Textures->Load(path)};
    EXPECT_EQ(Textures->Load(path), texture);
    EXPECT_EQ(Textures->Load(path.parent_path() / "." / path.filename()), texture) << "the same file";
    EXPECT_NE(Textures->Load(WriteImage("other.bmp")), texture);
    EXPECT_EQ(Textures->GetCount(), 2u);
    EXPECT_FALSE(Textures->Get(texture)->IsEmpty());
}

TEST_F(TextureStoreTest, AFileThatChangedIsLoadedAgain) {
    const auto path{WriteImage("image.bmp")};
    const auto before{Textures->Load(path)};
    Directory.Write("image.bmp", TestAssets::MakeBmp(1, 1, {{0, 255, 0, 255}}, true));
    std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds{5});
    const auto after{Textures->Load(path)};
    EXPECT_NE(after, before);
    EXPECT_EQ(ReadPixelsFromTop(Textures->Get(after)->GetImage()).Center().G, 255);
}

TEST_F(TextureStoreTest, AFileReadInAnotherWayIsAnotherTexture) {
    const auto path{WriteImage("image.bmp")};
    const auto color{Textures->Load(path)};
    const auto data{Textures->Load(path, TextureContent::Data)};
    EXPECT_NE(color, data);
    EXPECT_EQ(Textures->Get(color)->GetImage().GetFormat(), GpuFormat::RGBA8Srgb);
    EXPECT_EQ(Textures->Get(data)->GetImage().GetFormat(), GpuFormat::RGBA8);
}

TEST_F(TextureStoreTest, AMissingFileIsReportedOnce) {
    Log::Clear();
    const auto texture{Textures->Load(Directory.Path() / "missing.bmp")};
    Textures->Load(Directory.Path() / "missing.bmp");
    EXPECT_EQ(LogTesting::Messages(LogLevel::Error).size(), 1u);
    EXPECT_NE(Textures->Get(texture), nullptr);
}

TEST_F(TextureStoreTest, TexturesAreReleasedWithTheirLastReference) {
    const auto path{WriteImage("image.bmp")};
    const auto texture{Textures->Load(path)};
    Textures->AddReference(texture);
    Textures->AddReference(texture);
    Textures->Release(texture);
    EXPECT_NE(Textures->Get(texture), nullptr);
    Textures->Release(texture);
    EXPECT_EQ(Textures->Get(texture), nullptr);
    EXPECT_NE(Textures->Load(path), texture) << "a new one";
}

TEST_F(TextureStoreTest, MaterialsKeepTheirTextures) {
    entt::registry registry{};
    MaterialStore materials{registry, *Textures};
    const auto first{Textures->Load(WriteImage("first.bmp"))};
    const auto second{Textures->Load(WriteImage("second.bmp"))};
    const auto entity{registry.create()};
    const auto material{materials.Add({.TextureDiffuse = first, .TextureSpecular = first})};
    registry.emplace<Material>(entity, material);
    materials.Update(material, {.TextureDiffuse = second, .TextureSpecular = first});
    EXPECT_NE(Textures->Get(first), nullptr);
    materials.Update(material, {.TextureDiffuse = second});
    EXPECT_EQ(Textures->Get(first), nullptr);
    registry.destroy(entity);
    EXPECT_EQ(Textures->GetCount(), 0u);
}

// ---------------------------------------------------------------------------------------------------------------------
// LineDrawer
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A 64 x 64 view of a camera at the origin looking down -Z, with a 90 degrees FOV.
class LineDrawerTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        auto spec{ColorSpec(64, 64)};
        spec.ClearColor = glm::vec4{0.f, 0.f, 0.f, 1.f};
        Target = std::make_unique<Framebuffer>(Device(), spec);
        Pipelines = std::make_unique<PipelineSet>(Device(), Paths::GetSpirvDirectory());
        Lines = std::make_unique<LineDrawer>(Device(), Pipelines->Lines);
        Target->Bind();
    }

    [[nodiscard]] LineBatch BeginBatch(const glm::vec3 color = {0.f, 1.f, 0.f}) const {
        return Lines->BeginBatch(Camera.InvertWithoutScale(), ProjectionUtils::MakePerspective(glm::radians(90.f), 1.f, 0.1f, 100.f), color);
    }

    [[nodiscard]] PixelImage Image() const { return ReadPixels(Target->GetColorImage()); }

    static bool IsLit(const Pixel& pixel) { return pixel.R > 0 || pixel.G > 0 || pixel.B > 0; }

    [[nodiscard]] int LitPixels() const { return Image().Count(IsLit); }

    Transform Camera{};
    std::unique_ptr<PipelineSet> Pipelines{};
    std::unique_ptr<LineDrawer> Lines{};
    std::unique_ptr<Framebuffer> Target{};
};

}

TEST_F(LineDrawerTest, DrawsALineWithItsColor) {
    BeginBatch({1.f, 0.f, 0.f}).AddLine({-5.f, 0.f, -10.f}, {5.f, 0.f, -10.f});
    const auto image{Image()};
    const int red{image.Count([](const Pixel& pixel) { return pixel == Pixel{255, 0, 0, 255}; })};
    // Half of the width of the view.
    EXPECT_NEAR(red, 32, 2);
    EXPECT_EQ(red, image.Count(IsLit));
}

TEST_F(LineDrawerTest, LinesBehindTheCameraAreNotVisible) {
    BeginBatch().AddLine({-5.f, 0.f, 10.f}, {5.f, 0.f, 10.f});
    EXPECT_EQ(LitPixels(), 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// ParticleLineDrawer
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr std::size_t BufferCount{4};

// The same view, and particles in buffers of the GPU as the physics keeps them.
class ParticleLineDrawerTest : public LineDrawerTest {
protected:
    void SetUp() override {
        LineDrawerTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Drawer = std::make_unique<ParticleLineDrawer>(Device(), Pipelines->ParticleLines);
        for (auto buffer{0uz}; buffer < BufferCount; ++buffer) {
            Buffers.emplace_back(Device(), GpuBufferUsage::Storage);
        }
    }

    // Particles that are at positions and were at previousPositions, with these radii, and the constraints between them: red
    // lines for the constraints, green crosses for the particles.
    ParticleLines Send(const std::vector<glm::vec3>& positions, const std::vector<glm::vec3>& previousPositions, const std::vector<float>& radii,
                       const std::vector<DistanceConstraint>& constraints) {
        std::array<std::vector<glm::vec4>, 3> particles{};
        for (auto i{0uz}; i < positions.size(); ++i) {
            particles[0].emplace_back(positions[i], 1.f);
            particles[1].emplace_back(previousPositions[i], 1.f);
            particles[2].emplace_back(9.f, 9.f, 9.f, radii[i]);
        }
        for (auto buffer{0uz}; buffer < 3; ++buffer) {
            Buffers[buffer].SetData(particles[buffer]);
        }
        Buffers[3].SetData(constraints);
        return {.PositionBuffer = &Buffers[0],
                .PreviousPositionBuffer = &Buffers[1],
                .RadiusBuffer = &Buffers[2],
                .ConstraintBuffer = &Buffers[3],
                .ParticleCount = static_cast<uint32_t>(positions.size()),
                .ConstraintCount = static_cast<uint32_t>(constraints.size()),
                .ConstraintColor = {1.f, 0.f, 0.f},
                .ParticleColor = {0.f, 1.f, 0.f}};
    }

    void Draw(const ParticleLines& lines) const { Drawer->Draw(lines, Camera.InvertWithoutScale(), ProjectionUtils::MakePerspective(glm::radians(90.f), 1.f, 0.1f, 100.f)); }

    [[nodiscard]] int Count(const Pixel& color) const {
        return Image().Count([&](const Pixel& pixel) { return pixel == color; });
    }

    static constexpr Pixel Red{255, 0, 0, 255};
    static constexpr Pixel Green{0, 255, 0, 255};

    std::unique_ptr<ParticleLineDrawer> Drawer{};
    // Where the particles are, where they were, their radii, and the constraints.
    std::vector<GpuBuffer> Buffers{};
};

}

TEST_F(ParticleLineDrawerTest, DrawsALineAlongEachConstraint) {
    // Two particles that do not collide, 10 m apart and 10 m away, a third one elsewhere, and a constraint between the first two.
    const std::vector positions{glm::vec3{-5.f, 0.f, -10.f}, glm::vec3{5.f, 0.f, -10.f}, glm::vec3{0.f, 8.f, -10.f}};
    Draw(Send(positions, positions, {0.f, 0.f, 0.f}, {{.First = 0, .Second = 1, .RestLength = 10.f}}));
    // Half of the width of the view, and nothing else: no cross for what does not collide.
    EXPECT_NEAR(Count(Red), 32, 2);
    EXPECT_EQ(Count(Red), LitPixels());
}

TEST_F(ParticleLineDrawerTest, DrawsACrossAsLargeAsEachParticleThatCollides) {
    // 2 m across, 10 m away: a tenth of the view, 6 pixels, along X and along Y. Along Z it is seen from its end.
    const std::vector positions{glm::vec3{0.f, 0.f, -10.f}};
    Draw(Send(positions, positions, {1.f}, {}));
    const auto image{Image()};
    EXPECT_NEAR(Count(Green), 12, 4);
    EXPECT_EQ(Count(Green), LitPixels());
    EXPECT_EQ(Count(Red), 0);
}

TEST_F(ParticleLineDrawerTest, TheParticlesAreDrawnBetweenWhereTheyWereAndWhereTheyAre) {
    // A line across the view that was 8 m higher: drawn half way, 4 m over the middle of a view 20 m high, 13 pixels up.
    const std::vector positions{glm::vec3{-5.f, 0.f, -10.f}, glm::vec3{5.f, 0.f, -10.f}};
    const std::vector previousPositions{glm::vec3{-5.f, 8.f, -10.f}, glm::vec3{5.f, 8.f, -10.f}};
    auto lines{Send(positions, previousPositions, {0.f, 0.f}, {{.First = 0, .Second = 1, .RestLength = 10.f}})};
    lines.Alpha = 0.5f;
    Draw(lines);
    const auto image{Image()};
    auto rows{0};
    auto row{-1};
    for (int y{0}; y < 64; ++y) {
        if (image.At(32, y) == Red) {
            ++rows;
            row = y;
        }
    }
    EXPECT_EQ(rows, 1);
    EXPECT_NEAR(row, 32 + 13, 1);
}

TEST_F(ParticleLineDrawerTest, TheParticlesAreDrawnFromTheirOrigin) {
    // Behind the camera, with an origin that puts them in front of it.
    const std::vector positions{glm::vec3{-5.f, 0.f, 10.f}, glm::vec3{5.f, 0.f, 10.f}};
    auto lines{Send(positions, positions, {0.f, 0.f}, {{.First = 0, .Second = 1, .RestLength = 10.f}})};
    Draw(lines);
    EXPECT_EQ(LitPixels(), 0);
    lines.Origin = {0.f, 0.f, -20.f};
    Draw(lines);
    EXPECT_NEAR(Count(Red), 32, 2);
}

TEST_F(ParticleLineDrawerTest, WithNothingToDrawNothingIsDrawn) {
    Draw(ParticleLines{});
    const std::vector positions{glm::vec3{-5.f, 0.f, -10.f}, glm::vec3{5.f, 0.f, -10.f}};
    auto lines{Send(positions, positions, {1.f, 1.f}, {{.First = 0, .Second = 1, .RestLength = 10.f}})};
    lines.ParticleCount = 0;
    lines.ConstraintCount = 0;
    Draw(lines);
    EXPECT_EQ(LitPixels(), 0);
}

TEST_F(LineDrawerTest, DrawsTheEdgesOfABox) {
    BeginBatch({0.f, 1.f, 0.f}).AddBox({-5.f, -5.f, -10.f}, {5.f, 5.f, -9.f});
    const auto image{Image()};
    EXPECT_GT(image.Count(IsLit), 100);
    EXPECT_FALSE(IsLit(image.Center())) << "only the edges are drawn";
}

TEST_F(LineDrawerTest, DrawsASphere) {
    BeginBatch().AddSphere({0.f, 0.f, -10.f}, 5.f, 32);
    EXPECT_GT(LitPixels(), 60);
}

TEST_F(LineDrawerTest, FollowsTheCamera) {
    Camera.Position = {100.f, 0.f, 0.f};
    BeginBatch().AddLine({95.f, 0.f, -10.f}, {105.f, 0.f, -10.f});
    EXPECT_GT(LitPixels(), 20);
}

TEST_F(LineDrawerTest, ABatchIsDrawnWhenItIsDestroyed) {
    {
        auto batch{BeginBatch()};
        batch.AddLine({-5.f, 0.f, -10.f}, {5.f, 0.f, -10.f});
        batch.AddBox({-5.f, -5.f, -10.f}, {5.f, 5.f, -9.f});
        batch.AddSphere({0.f, 0.f, -10.f}, 2.f);
        EXPECT_EQ(LitPixels(), 0);
    }
    EXPECT_GT(LitPixels(), 0);
}

TEST_F(LineDrawerTest, ABatchIsDrawnOnlyOnce) {
    auto batch{BeginBatch()};
    batch.AddLine({-5.f, 0.f, -10.f}, {5.f, 0.f, -10.f});
    batch.Flush();
    EXPECT_GT(LitPixels(), 0);
    Target->Bind();// clears
    batch.Flush();
    EXPECT_EQ(LitPixels(), 0);
}

TEST_F(LineDrawerTest, AnEmptyBatchDrawsNothing) {
    { const auto batch{BeginBatch()}; }
    EXPECT_EQ(LitPixels(), 0);
}
