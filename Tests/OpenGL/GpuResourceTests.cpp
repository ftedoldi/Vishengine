// Framebuffers, buffers, meshes, textures, GPU timers and lines.

#include "Support/GlmTesting.h"
#include "Support/LogTesting.h"
#include "Support/OpenGLTest.h"
#include "Support/SceneTesting.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"

#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "RenderingComponents/FramebufferStore.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "AssetStores/TextureStore.h"
#include "AssetStores/Texture.h"
#include "Platform/Framebuffer.h"
#include "Platform/GlBuffer.h"
#include "Platform/GpuTimer.h"
#include "Physics/Constraints/ColoredConstraints.h"
#include "RenderingComponents/Debug/LineDrawer.h"
#include "RenderingComponents/Debug/ParticleLineDrawer.h"
#include "Resources/ParticleLines.h"
#include "Systems/TransformSystem.h"

#include <assimp/texture.h>
#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using TestAssets::Color;

namespace {

FramebufferSpec ColorSpec(const int width, const int height) {
    FramebufferSpec spec{};
    spec.Width = width;
    spec.Height = height;
    spec.ColorAttachments.push_back(AttachmentSpec{.Format = AttachmentFormat::RGBA8});
    spec.DepthAttachment = AttachmentSpec{.Format = AttachmentFormat::Depth24Stencil8, .Storage = AttachmentStorage::Renderbuffer};
    return spec;
}

}

// ---------------------------------------------------------------------------------------------------------------------
// Framebuffer
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class FramebufferTest : public OpenGLTest {};

}

TEST_F(FramebufferTest, CreatesItsAttachments) {
    const Framebuffer framebuffer{ColorSpec(64, 32)};
    const auto color{framebuffer.GetColorAttachmentID()};
    EXPECT_EQ(glIsTexture(color), GL_TRUE);
    EXPECT_EQ(TextureParameter(color, GL_TEXTURE_WIDTH), 64);
    EXPECT_EQ(TextureParameter(color, GL_TEXTURE_HEIGHT), 32);
    EXPECT_EQ(TextureParameter(color, GL_TEXTURE_INTERNAL_FORMAT), GL_RGBA8);
    EXPECT_EQ(glIsRenderbuffer(framebuffer.GetDepthAttachmentID()), GL_TRUE);
}

TEST_F(FramebufferTest, BindMakesItCurrentAndClearsIt) {
    auto spec{ColorSpec(16, 8)};
    spec.ClearColor = glm::vec4{1.f, 0.f, 1.f, 1.f};
    const Framebuffer framebuffer{spec};

    framebuffer.Bind();

    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT, viewport);
    EXPECT_THAT(viewport, testing::ElementsAre(0, 0, 16, 8));
    EXPECT_EQ(glCheckFramebufferStatus(GL_FRAMEBUFFER), static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));
    EXPECT_EQ(glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    const auto image{ReadTexture(framebuffer.GetColorAttachmentID())};
    EXPECT_EQ(image.Count([](const Pixel& pixel) { return pixel == Pixel{255, 0, 255, 255}; }), 16 * 8);
}

TEST_F(FramebufferTest, BindClearsTheDepth) {
    FramebufferSpec spec{.Width = 4, .Height = 4};
    spec.DepthAttachment = AttachmentSpec{.Format = AttachmentFormat::Depth32F};
    const Framebuffer framebuffer{spec};
    framebuffer.Bind();
    std::vector<float> depth(16, 0.f);
    glGetTextureImage(framebuffer.GetDepthAttachmentID(), 0, GL_DEPTH_COMPONENT, GL_FLOAT, static_cast<GLsizei>(depth.size() * sizeof(float)), depth.data());
    EXPECT_THAT(depth, testing::Each(1.f));
}

TEST_F(FramebufferTest, DepthOnlyFramebuffersAreComplete) {
    FramebufferSpec spec{.Width = 128, .Height = 128};
    spec.DepthAttachment = AttachmentSpec{.Format = AttachmentFormat::Depth32F};
    const Framebuffer framebuffer{spec};
    framebuffer.Bind();
    EXPECT_EQ(glCheckFramebufferStatus(GL_FRAMEBUFFER), static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));
    EXPECT_EQ(TextureParameter(framebuffer.GetDepthAttachmentID(), GL_TEXTURE_INTERNAL_FORMAT), GL_DEPTH_COMPONENT32F);
}

TEST_F(FramebufferTest, SupportsSeveralColorAttachments) {
    auto spec{ColorSpec(8, 8)};
    spec.ColorAttachments.push_back(AttachmentSpec{.Format = AttachmentFormat::RGB8});
    spec.ColorAttachments.push_back(AttachmentSpec{.Format = AttachmentFormat::RGBA8, .Storage = AttachmentStorage::Renderbuffer});
    const Framebuffer framebuffer{spec};
    EXPECT_NE(framebuffer.GetColorAttachmentID(0), framebuffer.GetColorAttachmentID(1));
    EXPECT_EQ(TextureParameter(framebuffer.GetColorAttachmentID(1), GL_TEXTURE_INTERNAL_FORMAT), GL_RGB8);
    EXPECT_EQ(glIsRenderbuffer(framebuffer.GetColorAttachmentID(2)), GL_TRUE);
}

TEST_F(FramebufferTest, WithoutDepthThereIsNoDepthAttachment) {
    auto spec{ColorSpec(8, 8)};
    spec.DepthAttachment.reset();
    const Framebuffer framebuffer{spec};
    EXPECT_EQ(framebuffer.GetDepthAttachmentID(), 0u);
    framebuffer.Bind();
}

TEST_F(FramebufferTest, AppliesFiltersAndWrapModes) {
    auto spec{ColorSpec(8, 8)};
    spec.ColorAttachments[0].MinFilter = TextureFilter::Nearest;
    spec.ColorAttachments[0].MagFilter = TextureFilter::Linear;
    spec.ColorAttachments[0].WrapS = TextureWrap::Repeat;
    spec.ColorAttachments[0].WrapT = TextureWrap::ClampToBorder;
    const Framebuffer framebuffer{spec};
    const auto parameter{[&](const GLenum name) {
        GLint value{};
        glGetTextureParameteriv(framebuffer.GetColorAttachmentID(), name, &value);
        return value;
    }};
    EXPECT_EQ(parameter(GL_TEXTURE_MIN_FILTER), GL_NEAREST);
    EXPECT_EQ(parameter(GL_TEXTURE_MAG_FILTER), GL_LINEAR);
    EXPECT_EQ(parameter(GL_TEXTURE_WRAP_S), GL_REPEAT);
    EXPECT_EQ(parameter(GL_TEXTURE_WRAP_T), GL_CLAMP_TO_BORDER);
}

TEST_F(FramebufferTest, ResizeRecreatesTheAttachments) {
    Framebuffer framebuffer{ColorSpec(16, 16)};
    framebuffer.Resize(100, 50);
    EXPECT_EQ(TextureParameter(framebuffer.GetColorAttachmentID(), GL_TEXTURE_WIDTH), 100);
    EXPECT_EQ(TextureParameter(framebuffer.GetColorAttachmentID(), GL_TEXTURE_HEIGHT), 50);
    framebuffer.Bind();
    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT, viewport);
    EXPECT_THAT(viewport, testing::ElementsAre(0, 0, 100, 50));
}

TEST_F(FramebufferTest, ResizeToAnEmptySizeIsIgnored) {
    Framebuffer framebuffer{ColorSpec(16, 16)};
    framebuffer.Resize(0, 50);
    framebuffer.Resize(50, 0);
    EXPECT_EQ(TextureParameter(framebuffer.GetColorAttachmentID(), GL_TEXTURE_WIDTH), 16);
}

TEST_F(FramebufferTest, FixedSizeFramebuffersAreNotResized) {
    auto spec{ColorSpec(16, 16)};
    spec.ResizableWithViewport = false;
    Framebuffer framebuffer{spec};
    framebuffer.Resize(100, 50);
    EXPECT_EQ(TextureParameter(framebuffer.GetColorAttachmentID(), GL_TEXTURE_WIDTH), 16);
}

TEST_F(FramebufferTest, ReleasesItsAttachments) {
    auto framebuffer{std::make_unique<Framebuffer>(ColorSpec(16, 16))};
    const auto color{framebuffer->GetColorAttachmentID()};
    const auto depth{framebuffer->GetDepthAttachmentID()};
    framebuffer.reset();
    EXPECT_EQ(glIsTexture(color), GL_FALSE);
    EXPECT_EQ(glIsRenderbuffer(depth), GL_FALSE);
}

TEST_F(FramebufferTest, TheStoreResizesOnlyTheRequestedFramebuffer) {
    FramebufferStore store{};
    const auto a{store.Add(std::make_unique<Framebuffer>(ColorSpec(16, 16)))};
    const auto b{store.Add(std::make_unique<Framebuffer>(ColorSpec(16, 16)))};
    store.Resize(a, 40, 20);
    EXPECT_EQ(TextureParameter(store.Get(a)->GetColorAttachmentID(), GL_TEXTURE_WIDTH), 40);
    EXPECT_EQ(TextureParameter(store.Get(b)->GetColorAttachmentID(), GL_TEXTURE_WIDTH), 16);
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

class MeshStoreTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        Meshes = std::make_unique<MeshStore>(Registry);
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
    EXPECT_EQ(glIsVertexArray(Meshes->GetVertexArray()), GL_TRUE);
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
    const auto version{Meshes->GetBoundsVersion()};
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
    // The bounds follow, and who keeps a copy of them can tell.
    EXPECT_VEC3_NEAR(Meshes->Get(mesh)->Bounds.Min, glm::vec3(-1.f, -5.f, -9.f), 0.f);
    EXPECT_VEC3_NEAR(Meshes->Get(mesh)->Bounds.Max, glm::vec3(7.f, 8.f, 6.f), 0.f);
    EXPECT_NE(Meshes->GetBoundsVersion(), version);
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
    const auto vertexArray{Meshes->GetVertexArray()};
    GLint indexBuffer{};
    glGetVertexArrayiv(vertexArray, GL_ELEMENT_ARRAY_BUFFER_BINDING, &indexBuffer);
    ASSERT_EQ(glIsBuffer(static_cast<GLuint>(indexBuffer)), GL_TRUE);
    Meshes.reset();
    EXPECT_EQ(glIsVertexArray(vertexArray), GL_FALSE);
    EXPECT_EQ(glIsBuffer(static_cast<GLuint>(indexBuffer)), GL_FALSE);
}

// ---------------------------------------------------------------------------------------------------------------------
// GlBuffer
// ---------------------------------------------------------------------------------------------------------------------

class GlBufferTest : public OpenGLTest {};

TEST_F(GlBufferTest, MadeByDefaultItHoldsNone) {
    EXPECT_EQ(GlBuffer{}.GetId(), 0u);
}

TEST_F(GlBufferTest, IsDeletedWithItsOwner) {
    uint32_t id{};
    {
        const auto buffer{GlBuffer::Create()};
        id = buffer.GetId();
        EXPECT_EQ(glIsBuffer(id), GL_TRUE);
    }
    EXPECT_EQ(glIsBuffer(id), GL_FALSE);
}

TEST_F(GlBufferTest, MoveTransfersTheOwnership) {
    auto source{GlBuffer::Create()};
    const auto id{source.GetId()};
    GlBuffer moved{std::move(source)};
    EXPECT_EQ(moved.GetId(), id);
    // What is left in the moved one is what is tested.
    EXPECT_EQ(source.GetId(), 0u);  // NOLINT(bugprone-use-after-move)

    auto target{GlBuffer::Create()};
    const auto replacedId{target.GetId()};
    target = std::move(moved);
    EXPECT_EQ(target.GetId(), id);
    EXPECT_EQ(glIsBuffer(id), GL_TRUE);
    EXPECT_EQ(glIsBuffer(replacedId), GL_FALSE) << "the replaced buffer must be deleted";
}

// ---------------------------------------------------------------------------------------------------------------------
// Texture
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr Color Red{255, 0, 0, 255};
constexpr Color Green{0, 255, 0, 255};
constexpr Color Blue{0, 0, 255, 255};
constexpr Color White{255, 255, 255, 255};

class TextureTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        Log::Clear();
    }

    PixelImage Load(const std::string& content) {
        const auto texture{Texture::FromFile(Directory.Write("image", content))};
        return texture ? ReadTexture(TextureID(*texture)) : PixelImage{};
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

TEST_F(TextureTest, LoadsAGrayscaleImage) {
    const auto image{Load(TestAssets::MakeGrayscale(4, 1, {0, 100, 200, 255}))};
    EXPECT_EQ(image.At(1, 0).R, 100);
    EXPECT_EQ(image.At(3, 0).R, 255);
}

TEST_F(TextureTest, UsesMipmapFiltering) {
    auto texture{Texture::FromFile(Directory.Write("image", TestAssets::MakeBmp(2, 2, {Red, Red, Red, Red}, true)).string()).value()};
    GLint filter{};
    glGetTextureParameteriv(TextureID(texture), GL_TEXTURE_MIN_FILTER, &filter);
    EXPECT_EQ(filter, GL_LINEAR_MIPMAP_LINEAR);
}

TEST_F(TextureTest, MissingFilesAreReported) {
    const auto texture{Texture::FromFile(Directory.Path() / "missing.png")};
    ASSERT_FALSE(texture.has_value());
    EXPECT_THAT(texture.error(), testing::AllOf(testing::HasSubstr("Failed to load a texture"), testing::HasSubstr("missing.png")));
    EXPECT_TRUE(LogTesting::Messages(LogLevel::Error).empty()) << "whoever asked for the texture decides what to do with the failure";
}

TEST_F(TextureTest, CorruptedFilesAreReported) {
    const auto texture{Texture::FromFile(Directory.Write("image", "this is not an image"))};
    ASSERT_FALSE(texture.has_value());
    EXPECT_THAT(texture.error(), testing::HasSubstr("Failed to load a texture"));
}

TEST_F(TextureTest, LoadsAnEmbeddedImage) {
    const auto embedded{MakeEmbedded(TestAssets::MakeBmp(1, 2, {Red, Blue}, true))};
    const auto texture{Texture::FromEmbedded(embedded.get()).value()};
    const auto image{ReadTexture(TextureID(texture))};
    // Embedded images are not flipped: row 0 is the top one.
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(0, 1), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, CorruptedEmbeddedImagesAreReported) {
    const auto embedded{MakeEmbedded("this is not an image")};
    const auto texture{Texture::FromEmbedded(embedded.get())};
    ASSERT_FALSE(texture.has_value());
    EXPECT_THAT(texture.error(), testing::HasSubstr("Failed to load an embedded texture"));
}

TEST_F(TextureTest, BindsToTheRequestedUnit) {
    auto texture{Texture::FromFile(Directory.Write("image", TestAssets::MakeBmp(1, 1, {Red}, true)).string()).value()};
    texture.BindTexture(3);
    glActiveTexture(GL_TEXTURE3);
    GLint bound{};
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    EXPECT_NE(bound, 0);
    EXPECT_EQ(static_cast<uint32_t>(bound), TextureID(texture));
}

TEST_F(TextureTest, MoveTransfersTheOwnership) {
    auto source{Texture::FromFile(Directory.Write("image", TestAssets::MakeBmp(1, 1, {Red}, true)).string()).value()};
    const auto id{TextureID(source)};

    Texture moved{std::move(source)};
    EXPECT_EQ(TextureID(moved), id);
    // What is left in the moved one is what is tested.
    EXPECT_EQ(TextureID(source), 0u);  // NOLINT(bugprone-use-after-move)

    auto target{Texture::FromFile(Directory.Write("image", TestAssets::MakeBmp(1, 1, {Blue}, true)).string()).value()};
    const auto replacedId{TextureID(target)};
    target = std::move(moved);
    EXPECT_EQ(TextureID(target), id);
    EXPECT_EQ(glIsTexture(replacedId), GL_FALSE) << "the replaced texture must be released";
}

TEST_F(TextureTest, ReleasesTheTexture) {
    uint32_t id{};
    {
        auto texture{Texture::FromFile(Directory.Write("image", TestAssets::MakeBmp(1, 1, {Red}, true)).string()).value()};
        id = TextureID(texture);
        EXPECT_EQ(glIsTexture(id), GL_TRUE);
    }
    EXPECT_EQ(glIsTexture(id), GL_FALSE);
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
    const auto texture{Texture::FromEmbedded(&embedded).value()};
    ASSERT_NE(TextureID(texture), 0u);
    const auto image{ReadTexture(TextureID(texture))};
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(1, 0), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, LoadsGrayscaleImagesOfAnyWidth) {
    const auto image{Load(TestAssets::MakeGrayscale(3, 2, {10, 20, 30, 10, 20, 30}))};
    for (const int y : {0, 1}) {
        EXPECT_EQ(image.At(0, y).R, 10) << "row " << y;
        EXPECT_EQ(image.At(2, y).R, 30) << "row " << y;
    }
}

TEST_F(TextureTest, TheFirstRowIsTheTopOfTheImage) {
    const auto image{Load(TestAssets::MakeBmp(1, 2, {Red, Blue}, true))};
    EXPECT_EQ(image.At(0, 0), (Pixel{255, 0, 0, 255}));
    EXPECT_EQ(image.At(0, 1), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, DoesNotChangeTheGlobalUnpackAlignment) {
    Load(TestAssets::MakeBmp(3, 1, {Red, Red, Red}, false));
    GLint alignment{};
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    EXPECT_EQ(alignment, 4);
}

TEST_F(TextureTest, AssigningReplacesTheImage) {
    auto texture{Texture::FromFile(Directory.Write("first", TestAssets::MakeBmp(1, 1, {Red}, true))).value()};
    texture = Texture::FromFile(Directory.Write("second", TestAssets::MakeBmp(1, 1, {Blue}, true))).value();
    EXPECT_EQ(ReadTexture(TextureID(texture)).Center(), (Pixel{0, 0, 255, 255}));
}

TEST_F(TextureTest, LoadsFilesWithUnicodeNames) {
    auto texture{Texture::FromFile(Directory.Write(std::filesystem::path{u8"citt\u00E0 \u30E2\u30C7\u30EB.bmp"}, TestAssets::MakeBmp(1, 1, {Red}, true))).value()};
    ASSERT_NE(TextureID(texture), 0u);
    EXPECT_EQ(ReadTexture(TextureID(texture)).Center(), (Pixel{255, 0, 0, 255}));
}

TEST_F(TextureTest, HasMipmaps) {
    const auto levelsOf{[this](const int width, const int height) {
        auto texture{Texture::FromFile(Directory.Write("image", TestAssets::MakeBmp(width, height, std::vector(static_cast<std::size_t>(width * height), Red), true))).value()};
        GLint levels{};
        glGetTextureParameteriv(TextureID(texture), GL_TEXTURE_IMMUTABLE_LEVELS, &levels);
        // The smallest level is filled too.
        std::array<uint8_t, 4> pixel{};
        glGetTextureImage(TextureID(texture), levels - 1, GL_RGBA, GL_UNSIGNED_BYTE, 4, pixel.data());
        EXPECT_THAT(pixel, testing::ElementsAre(255, 0, 0, 255));
        return levels;
    }};
    EXPECT_EQ(levelsOf(1, 1), 1);
    EXPECT_EQ(levelsOf(4, 4), 3);
    EXPECT_EQ(levelsOf(5, 2), 3);
    EXPECT_EQ(levelsOf(2, 16), 5);
}

// ---------------------------------------------------------------------------------------------------------------------
// GpuTimer
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class GpuTimerTest : public OpenGLTest {};

}

TEST_F(GpuTimerTest, HasNoResultAtFirst) {
    const GpuTimer timer{};
    EXPECT_FALSE(timer.GetLatestMilliseconds().has_value());
}

TEST_F(GpuTimerTest, ReturnsAResultOnceTheGpuIsDone) {
    GpuTimer timer{};
    timer.Begin();
    glClear(GL_COLOR_BUFFER_BIT);
    timer.End();
    EXPECT_FALSE(timer.GetLatestMilliseconds().has_value()) << "results are collected by the next Begin()";
    glFinish();
    timer.Begin();
    timer.End();
    ASSERT_TRUE(timer.GetLatestMilliseconds().has_value());
    EXPECT_GE(*timer.GetLatestMilliseconds(), 0.f);
    EXPECT_LT(*timer.GetLatestMilliseconds(), 10000.f);
}

TEST_F(GpuTimerTest, CanBeUsedForManyFramesWithoutWaiting) {
    GpuTimer timer{};
    for (int i{0}; i < 100; ++i) {
        timer.Begin();
        timer.End();
    }
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(FramebufferTest, CanBePresentedToTheWindow) {
    auto spec{ColorSpec(64, 64)};
    spec.ClearColor = glm::vec4{0.f, 1.f, 0.f, 1.f};
    const Framebuffer framebuffer{spec};
    framebuffer.Bind();
    framebuffer.PresentToWindow(320, 240);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glFinish();
    Pixel pixel{};
    glReadPixels(160, 120, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
    EXPECT_EQ(pixel.G, 255);
    EXPECT_EQ(pixel.R, 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// TextureStore
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class TextureStoreTest : public OpenGLTest {
protected:
    std::filesystem::path WriteImage(const std::string& name) { return Directory.Write(name, TestAssets::MakeBmp(1, 1, {{255, 0, 0, 255}}, true)); }

    TempDirectory Directory{};
    TextureStore Textures{};
};

}

TEST_F(TextureStoreTest, AFileIsLoadedOnce) {
    const auto path{WriteImage("image.bmp")};
    const auto texture{Textures.Load(path)};
    EXPECT_EQ(Textures.Load(path), texture);
    EXPECT_EQ(Textures.Load(path.parent_path() / "." / path.filename()), texture) << "the same file";
    EXPECT_NE(Textures.Load(WriteImage("other.bmp")), texture);
    EXPECT_EQ(Textures.GetCount(), 2u);
    EXPECT_NE(TextureID(*Textures.Get(texture)), 0u);
}

TEST_F(TextureStoreTest, AFileThatChangedIsLoadedAgain) {
    const auto path{WriteImage("image.bmp")};
    const auto before{Textures.Load(path)};
    Directory.Write("image.bmp", TestAssets::MakeBmp(1, 1, {{0, 255, 0, 255}}, true));
    std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds{5});
    const auto after{Textures.Load(path)};
    EXPECT_NE(after, before);
    EXPECT_EQ(ReadTexture(TextureID(*Textures.Get(after))).Center().G, 255);
}

TEST_F(TextureStoreTest, AMissingFileIsReportedOnce) {
    Log::Clear();
    const auto texture{Textures.Load(Directory.Path() / "missing.bmp")};
    Textures.Load(Directory.Path() / "missing.bmp");
    EXPECT_EQ(LogTesting::Messages(LogLevel::Error).size(), 1u);
    EXPECT_NE(Textures.Get(texture), nullptr);
}

TEST_F(TextureStoreTest, TexturesAreReleasedWithTheirLastReference) {
    const auto path{WriteImage("image.bmp")};
    const auto texture{Textures.Load(path)};
    const auto id{TextureID(*Textures.Get(texture))};
    Textures.AddReference(texture);
    Textures.AddReference(texture);
    Textures.Release(texture);
    EXPECT_EQ(glIsTexture(id), GL_TRUE);
    Textures.Release(texture);
    EXPECT_EQ(glIsTexture(id), GL_FALSE);
    EXPECT_EQ(Textures.Get(texture), nullptr);
    EXPECT_NE(Textures.Load(path), texture) << "a new one";
}

TEST_F(TextureStoreTest, MaterialsKeepTheirTextures) {
    entt::registry registry{};
    MaterialStore materials{registry, Textures};
    const auto first{Textures.Load(WriteImage("first.bmp"))};
    const auto second{Textures.Load(WriteImage("second.bmp"))};
    const auto entity{registry.create()};
    const auto material{materials.Add({.TextureDiffuse = first, .TextureSpecular = first})};
    registry.emplace<Material>(entity, material);
    materials.Update(material, {.TextureDiffuse = second, .TextureSpecular = first});
    EXPECT_NE(Textures.Get(first), nullptr);
    materials.Update(material, {.TextureDiffuse = second});
    EXPECT_EQ(Textures.Get(first), nullptr);
    registry.destroy(entity);
    EXPECT_EQ(Textures.GetCount(), 0u);
}

// ---------------------------------------------------------------------------------------------------------------------
// LineDrawer
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// A 64 x 64 view of a camera at the origin looking down -Z, with a 90 degrees FOV.
class LineDrawerTest : public OpenGLTest {
protected:
    void SetUp() override {
        OpenGLTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        auto spec{ColorSpec(64, 64)};
        spec.ClearColor = glm::vec4{0.f, 0.f, 0.f, 1.f};
        Target = std::make_unique<Framebuffer>(spec);
        Lines = std::make_unique<LineDrawer>();
        Target->Bind();
    }

    [[nodiscard]] LineBatch BeginBatch(const glm::vec3 color = {0.f, 1.f, 0.f}) const {
        return Lines->BeginBatch(Camera.Invert(), glm::perspective(glm::radians(90.f), 1.f, 0.1f, 100.f), color);
    }

    [[nodiscard]] PixelImage Image() const { return ReadTexture(Target->GetColorAttachmentID()); }

    static bool IsLit(const Pixel& pixel) { return pixel.R > 0 || pixel.G > 0 || pixel.B > 0; }

    [[nodiscard]] int LitPixels() const { return Image().Count(IsLit); }

    Transform Camera{};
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

// The same view, and particles in buffers of the GPU as the physics keeps them.
class ParticleLineDrawerTest : public LineDrawerTest {
protected:
    void SetUp() override {
        LineDrawerTest::SetUp();
        if (!HasOpenGL()) {
            return;
        }
        Drawer = std::make_unique<ParticleLineDrawer>();
        glCreateBuffers(4, Buffers.data());
    }

    void TearDown() override {
        glDeleteBuffers(4, Buffers.data());
        LineDrawerTest::TearDown();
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
            glNamedBufferData(Buffers[buffer], static_cast<GLsizeiptr>(particles[buffer].size() * sizeof(glm::vec4)), particles[buffer].data(), GL_DYNAMIC_DRAW);
        }
        glNamedBufferData(Buffers[3], static_cast<GLsizeiptr>(constraints.size() * sizeof(DistanceConstraint)), constraints.data(), GL_DYNAMIC_DRAW);
        return {.PositionBuffer = Buffers[0],
                .PreviousPositionBuffer = Buffers[1],
                .RadiusBuffer = Buffers[2],
                .ConstraintBuffer = Buffers[3],
                .ParticleCount = static_cast<uint32_t>(positions.size()),
                .ConstraintCount = static_cast<uint32_t>(constraints.size()),
                .ConstraintColor = {1.f, 0.f, 0.f},
                .ParticleColor = {0.f, 1.f, 0.f}};
    }

    void Draw(const ParticleLines& lines) const { Drawer->Draw(lines, Camera.Invert(), glm::perspective(glm::radians(90.f), 1.f, 0.1f, 100.f)); }

    [[nodiscard]] int Count(const Pixel& color) const {
        return Image().Count([&](const Pixel& pixel) { return pixel == color; });
    }

    static constexpr Pixel Red{255, 0, 0, 255};
    static constexpr Pixel Green{0, 255, 0, 255};

    std::unique_ptr<ParticleLineDrawer> Drawer{};
    std::array<GLuint, 4> Buffers{};
};

}

TEST_F(ParticleLineDrawerTest, DrawsALineAlongEachConstraint) {
    if (!HasOpenGL()) { return; }
    // Two particles that do not collide, 10 m apart and 10 m away, a third one elsewhere, and a constraint between the first two.
    const std::vector positions{glm::vec3{-5.f, 0.f, -10.f}, glm::vec3{5.f, 0.f, -10.f}, glm::vec3{0.f, 8.f, -10.f}};
    Draw(Send(positions, positions, {0.f, 0.f, 0.f}, {{.First = 0, .Second = 1, .RestLength = 10.f}}));
    // Half of the width of the view, and nothing else: no cross for what does not collide.
    EXPECT_NEAR(Count(Red), 32, 2);
    EXPECT_EQ(Count(Red), LitPixels());
}

TEST_F(ParticleLineDrawerTest, DrawsACrossAsLargeAsEachParticleThatCollides) {
    if (!HasOpenGL()) { return; }
    // 2 m across, 10 m away: a tenth of the view, 6 pixels, along X and along Y. Along Z it is seen from its end.
    const std::vector positions{glm::vec3{0.f, 0.f, -10.f}};
    Draw(Send(positions, positions, {1.f}, {}));
    const auto image{Image()};
    EXPECT_NEAR(Count(Green), 12, 4);
    EXPECT_EQ(Count(Green), LitPixels());
    EXPECT_EQ(Count(Red), 0);
}

TEST_F(ParticleLineDrawerTest, TheParticlesAreDrawnBetweenWhereTheyWereAndWhereTheyAre) {
    if (!HasOpenGL()) { return; }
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
    if (!HasOpenGL()) { return; }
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
    if (!HasOpenGL()) { return; }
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
