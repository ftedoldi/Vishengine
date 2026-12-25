#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuRenderTarget.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"
#include "Support/GpuTest.h"

#include <array>
#include <cstdint>
#include <vector>

namespace {

// The block PushConstants of the test shaders (std140).
struct DrawConstants {
    std::array<float, 4> Color{};
    float Depth{0.f};
    float Lod{0.f};
};

constexpr GpuFormat ColorFormat{GpuFormat::RGBA8};
constexpr uint32_t Size{8};

GpuImageSpec ColorSpec(const uint32_t width = Size, const uint32_t height = Size) {
    return {.Width = width, .Height = height, .Format = ColorFormat, .MipLevels = 1, .Usage = GpuImageUsage::ColorAttachment | GpuImageUsage::Sampled};
}

constexpr GpuImageSpec DepthSpec{.Width = Size, .Height = Size, .Format = GpuFormat::Depth32, .MipLevels = 1,
                                 .Usage = GpuImageUsage::DepthAttachment | GpuImageUsage::Sampled};

GpuClear ClearTo(const float red, const float green, const float blue, const float alpha) {
    return {.Color = glm::vec4{red, green, blue, alpha}, .Depth = VE::DepthRange::FarthestDepth};
}

}

class GpuDrawTest : public GpuTest {
protected:
    [[nodiscard]] static GpuPipeline SolidPipeline(const bool hasDepth = false, const GpuDepthTest depthTest = GpuDepthTest::Greater) {
        return GpuPipeline::Graphics(Device(), ShaderFile("Fullscreen.vert.spv"), ShaderFile("SolidColor.frag.spv"),
                                     {.ColorFormats = {ColorFormat}, .DepthFormat = hasDepth ? std::optional{GpuFormat::Depth32} : std::nullopt, .DepthTest = depthTest});
    }

    static void Target(const GpuImage& color, const GpuImage* const depth = nullptr) {
        const std::array colors{&color};
        Device().GetCommands().SetRenderTarget(colors, depth);
    }
};

TEST_F(GpuDrawTest, AnImageIsClearedToAColor) {
    const GpuImage image{Device(), ColorSpec()};
    Target(image);
    Device().GetCommands().ClearRenderTarget(ClearTo(1.f, 0.f, 0.f, 1.f));
    for (const auto& texel : ReadTexels(image)) {
        EXPECT_EQ(texel, (Texel{255, 0, 0, 255}));
    }
}

TEST_F(GpuDrawTest, AClearAndTheDrawsAfterItAreOneScope) {
    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Positions.vert.spv"), ShaderFile("SolidColor.frag.spv"),
                                        {.VertexBuffers = {GpuVertexFormat::Float3}, .ColorFormats = {ColorFormat}})};
    const std::vector<std::array<float, 3>> corners{{-0.5f, -0.5f, 0.f}, {0.5f, -0.5f, 0.f}, {0.f, 0.5f, 0.f}};
    GpuBuffer vertices{Device(), GpuBufferUsage::Vertex};
    const GpuImage image{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(image);
    const auto scopesBefore{commands.GetStatistics().RenderScopes};
    commands.ClearRenderTarget(ClearTo(1.f, 0.f, 0.f, 1.f));
    // What a pass does between its clear and its draws: it does not need the image.
    vertices.SetData(corners);
    commands.Use(pipeline);
    commands.BindVertexBuffer(0, vertices);
    commands.SetPushConstants(DrawConstants{.Color = {1.f, 1.f, 1.f, 1.f}});
    commands.Draw(3);
    commands.Draw(3);
    EXPECT_EQ(commands.GetStatistics().RenderScopes - scopesBefore, 1u);
    const auto texels{ReadTexels(image)};
    EXPECT_EQ(texels[4 * Size + 4], (Texel{255, 255, 255, 255})) << "the triangle";
    EXPECT_EQ(texels[0], (Texel{255, 0, 0, 255})) << "what it was cleared to";
}

TEST_F(GpuDrawTest, AClearAfterAnotherAddsToIt) {
    const GpuImage image{Device(), ColorSpec()};
    const GpuImage depth{Device(), DepthSpec};
    auto& commands{Device().GetCommands()};
    Target(image, &depth);
    commands.ClearRenderTarget(ClearTo(1.f, 0.f, 0.f, 1.f));
    commands.ClearRenderTarget({.Color = glm::vec4{0.f, 0.f, 1.f, 1.f}});
    // No draw follows: the images are cleared all the same, the color to the last one and the depth to the only one.
    for (const auto& texel : ReadTexels(image)) {
        EXPECT_EQ(texel, (Texel{0, 0, 255, 255}));
    }
    for (const float texel : ReadDepths(depth)) {
        EXPECT_EQ(texel, VE::DepthRange::FarthestDepth);
    }
}

TEST_F(GpuDrawTest, AClearIsNotLostWhenTheTargetChanges) {
    const GpuImage first{Device(), ColorSpec()};
    const GpuImage second{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(first);
    commands.ClearRenderTarget(ClearTo(0.f, 1.f, 0.f, 1.f));
    Target(second);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 1.f, 1.f));
    for (const auto& texel : ReadTexels(first)) {
        EXPECT_EQ(texel, (Texel{0, 255, 0, 255}));
    }
    for (const auto& texel : ReadTexels(second)) {
        EXPECT_EQ(texel, (Texel{0, 0, 255, 255}));
    }
}

TEST_F(GpuDrawTest, ATriangleFillsATarget) {
    auto pipeline{SolidPipeline()};
    const GpuImage image{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(image);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
    commands.Use(pipeline);
    commands.SetPushConstants(DrawConstants{.Color = {1.f, 0.4f, 0.f, 1.f}});
    commands.Draw(3);
    for (const auto& texel : ReadTexels(image)) {
        EXPECT_EQ(texel, (Texel{255, 102, 0, 255}));
    }
}

TEST_F(GpuDrawTest, TheDepthTestKeepsTheNearest) {
    auto pipeline{SolidPipeline(true)};
    const GpuImage image{Device(), ColorSpec()};
    const GpuImage depth{Device(), DepthSpec};
    auto& commands{Device().GetCommands()};
    for (const bool isNearFirst : {true, false}) {
        Target(image, &depth);
        commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
        commands.Use(pipeline);
        constexpr DrawConstants near{.Color = {0.f, 1.f, 0.f, 1.f}, .Depth = 0.75f};
        constexpr DrawConstants far{.Color = {1.f, 0.f, 0.f, 1.f}, .Depth = 0.25f};
        commands.SetPushConstants(isNearFirst ? near : far);
        commands.Draw(3);
        commands.SetPushConstants(isNearFirst ? far : near);
        commands.Draw(3);
        for (const auto& texel : ReadTexels(image)) {
            EXPECT_EQ(texel, (Texel{0, 255, 0, 255})) << (isNearFirst ? "near first" : "far first");
        }
    }
}

TEST_F(GpuDrawTest, TheEqualDepthTestDrawsOnlyWhereTheDepthIsTheSame) {
    auto pipeline{SolidPipeline(true, GpuDepthTest::Equal)};
    const GpuImage image{Device(), ColorSpec()};
    const GpuImage depth{Device(), DepthSpec};
    auto& commands{Device().GetCommands()};
    Target(image, &depth);
    commands.ClearRenderTarget({.Color = glm::vec4{0.f, 0.f, 0.f, 1.f}, .Depth = 0.5f});
    commands.Use(pipeline);
    for (const auto& constants : {DrawConstants{.Color = {1.f, 0.f, 0.f, 1.f}, .Depth = 0.25f}, DrawConstants{.Color = {0.f, 1.f, 0.f, 1.f}, .Depth = 0.5f},
                                  DrawConstants{.Color = {0.f, 0.f, 1.f, 1.f}, .Depth = 0.75f}}) {
        commands.SetPushConstants(constants);
        commands.Draw(3);
    }
    for (const auto& texel : ReadTexels(image)) {
        EXPECT_EQ(texel, (Texel{0, 255, 0, 255})) << "neither the nearer nor the farther one";
    }
}

TEST_F(GpuDrawTest, DrawsOnAnImageThatIsStillBoundToASamplerStayInOneScope) {
    auto pipeline{SolidPipeline(true)};
    const GpuImage image{Device(), ColorSpec()};
    const GpuImage depth{Device(), DepthSpec};
    auto& commands{Device().GetCommands()};
    // As the shadow map: bound by the pass that reads it, and still bound when the next frame draws on it.
    commands.BindTexture(VE::Bindings::ShadowMapBinding, depth, Device().GetSampler({.Compare = true}));
    Target(image, &depth);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
    commands.Use(pipeline);
    commands.SetPushConstants(DrawConstants{.Color = {0.f, 1.f, 0.f, 1.f}, .Depth = 0.5f});
    const auto scopesBefore{commands.GetStatistics().RenderScopes};
    for (int draw{0}; draw < 3; ++draw) {
        commands.Draw(3);
    }
    EXPECT_EQ(commands.GetStatistics().RenderScopes - scopesBefore, 1u);
    for (const auto& texel : ReadTexels(image)) {
        EXPECT_EQ(texel, (Texel{0, 255, 0, 255}));
    }
}

TEST_F(GpuDrawTest, ATextureIsSampledAfterItWasUploaded) {
    // 2 x 2 texels, the first row of the image is the top row of the texture.
    const std::vector<Texel> texels{{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 255, 255}};
    const GpuImage texture{Device(), {.Width = 2, .Height = 2, .Format = ColorFormat, .MipLevels = 1, .Usage = GpuImageUsage::Sampled}};
    auto& commands{Device().GetCommands()};
    commands.Update(texture, 0, std::as_bytes(std::span{texels}));

    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Fullscreen.vert.spv"), ShaderFile("SampleTexture.frag.spv"), {.ColorFormats = {ColorFormat}})};
    const GpuImage image{Device(), ColorSpec(2, 2)};
    Target(image);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
    commands.Use(pipeline);
    commands.BindTexture(VE::Bindings::TextureDiffuseBinding, texture, Device().GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest}));
    commands.SetPushConstants(DrawConstants{});
    commands.Draw(3);
    // The target has y up as in OpenGL: the rows of the texture come in the other order.
    const auto result{ReadTexels(image)};
    EXPECT_EQ(result[0], texels[2]);
    EXPECT_EQ(result[1], texels[3]);
    EXPECT_EQ(result[2], texels[0]);
    EXPECT_EQ(result[3], texels[1]);
}

TEST_F(GpuDrawTest, MipmapsAreMadeFromTheFirstLevel) {
    // 4 x 4 texels, the left half white and the right half black.
    std::vector<Texel> texels(16);
    for (uint32_t i{0}; i < 16; ++i) {
        texels[i] = i % 4 < 2 ? Texel{255, 255, 255, 255} : Texel{0, 0, 0, 255};
    }
    const GpuImage texture{Device(), {.Width = 4, .Height = 4, .Format = ColorFormat, .MipLevels = 3, .Usage = GpuImageUsage::Sampled}};
    auto& commands{Device().GetCommands()};
    commands.Update(texture, 0, std::as_bytes(std::span{texels}));
    commands.GenerateMipmaps(texture);

    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Fullscreen.vert.spv"), ShaderFile("SampleTexture.frag.spv"), {.ColorFormats = {ColorFormat}})};
    const GpuImage image{Device(), ColorSpec(2, 2)};
    Target(image);
    commands.Use(pipeline);
    commands.BindTexture(VE::Bindings::TextureDiffuseBinding, texture, Device().GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest, .UsesMipmaps = true}));
    // The first mip level is 2 x 2: white on the left, black on the right.
    commands.SetPushConstants(DrawConstants{.Lod = 1.f});
    commands.Draw(3);
    auto result{ReadTexels(image)};
    EXPECT_EQ(result[0], (Texel{255, 255, 255, 255}));
    EXPECT_EQ(result[1], (Texel{0, 0, 0, 255}));
    // The last level is the average of all: half.
    commands.SetPushConstants(DrawConstants{.Lod = 2.f});
    commands.Draw(3);
    result = ReadTexels(image);
    EXPECT_NEAR(result[0][0], 128, 1);
}

TEST_F(GpuDrawTest, TheVerticesComeFromABuffer) {
    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Positions.vert.spv"), ShaderFile("SolidColor.frag.spv"),
                                        {.VertexBuffers = {GpuVertexFormat::Float3}, .ColorFormats = {ColorFormat}})};
    const std::vector<std::array<float, 3>> corners{{-0.5f, -0.5f, 0.f}, {0.5f, -0.5f, 0.f}, {0.f, 0.5f, 0.f}};
    GpuBuffer vertices{Device(), GpuBufferUsage::Vertex};
    vertices.SetData(corners);
    const GpuImage image{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(image);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
    commands.Use(pipeline);
    commands.BindVertexBuffer(0, vertices);
    commands.SetPushConstants(DrawConstants{.Color = {1.f, 1.f, 1.f, 1.f}});
    commands.Draw(3);
    const auto texels{ReadTexels(image)};
    EXPECT_EQ(texels[4 * Size + 4], (Texel{255, 255, 255, 255})) << "the middle";
    EXPECT_EQ(texels[0], (Texel{0, 0, 0, 255})) << "a corner";
    // The base of the triangle is the lower one, as in OpenGL: the row 5 is just above it, the row 6 below it, the row 1 above its tip.
    EXPECT_EQ(texels[5 * Size + 4], (Texel{255, 255, 255, 255}));
    EXPECT_EQ(texels[6 * Size + 4], (Texel{0, 0, 0, 255}));
    EXPECT_EQ(texels[1 * Size + 4], (Texel{0, 0, 0, 255}));
}

TEST_F(GpuDrawTest, DrawsNeedNoBarrierBetweenThemAndAWriteAfterThemDoes) {
    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Positions.vert.spv"), ShaderFile("SolidColor.frag.spv"),
                                        {.VertexBuffers = {GpuVertexFormat::Float3}, .ColorFormats = {ColorFormat}})};
    const std::vector<std::array<float, 3>> corners{{-0.5f, -0.5f, 0.f}, {0.5f, -0.5f, 0.f}, {0.f, 0.5f, 0.f}};
    GpuBuffer vertices{Device(), GpuBufferUsage::Vertex};
    vertices.SetData(corners);
    const GpuImage image{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(image);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
    commands.Use(pipeline);
    commands.BindVertexBuffer(0, vertices);
    commands.SetPushConstants(DrawConstants{.Color = {1.f, 1.f, 1.f, 1.f}});
    // The first draw waits for the vertices to be written.
    commands.Draw(3);
    const auto barriersBefore{commands.GetStatistics().BufferBarriers};
    const auto barriers{[&] { return commands.GetStatistics().BufferBarriers - barriersBefore; }};
    commands.Draw(3);
    commands.Draw(3);
    EXPECT_EQ(barriers(), 0u) << "draws only read";
    vertices.Update(0, corners);
    EXPECT_EQ(barriers(), 1u) << "what the draws read is not written before they are done";
    commands.Draw(3);
    EXPECT_EQ(barriers(), 2u) << "and the draw after it reads what was written";
}

TEST_F(GpuDrawTest, ATriangleThatShowsItsBackIsLeftOutUnlessCullingIsOff) {
    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Positions.vert.spv"), ShaderFile("SolidColor.frag.spv"),
                                        {.VertexBuffers = {GpuVertexFormat::Float3}, .ColorFormats = {ColorFormat}})};
    // Clockwise.
    const std::vector<std::array<float, 3>> corners{{-0.5f, -0.5f, 0.f}, {0.f, 0.5f, 0.f}, {0.5f, -0.5f, 0.f}};
    GpuBuffer vertices{Device(), GpuBufferUsage::Vertex};
    vertices.SetData(corners);
    const GpuImage image{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(image);
    commands.Use(pipeline);
    commands.BindVertexBuffer(0, vertices);
    commands.SetPushConstants(DrawConstants{.Color = {1.f, 1.f, 1.f, 1.f}});
    for (const bool culls : {true, false}) {
        commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
        commands.SetCullBackFaces(culls);
        commands.Draw(3);
        EXPECT_EQ(ReadTexels(image)[4 * Size + 4], culls ? (Texel{0, 0, 0, 255}) : (Texel{255, 255, 255, 255}));
    }
}

TEST_F(GpuDrawTest, AnIndexedIndirectDrawUsesTheCommandsOfABuffer) {
    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Positions.vert.spv"), ShaderFile("SolidColor.frag.spv"),
                                        {.VertexBuffers = {GpuVertexFormat::Float3}, .ColorFormats = {ColorFormat}})};
    const std::vector<std::array<float, 3>> corners{{0.f, 0.f, 0.f}, {-0.5f, -0.5f, 0.f}, {0.5f, -0.5f, 0.f}, {0.f, 0.5f, 0.f}};
    // Two triangles with the corner of the middle, the second with no instance: only the first is drawn.
    const std::vector<uint32_t> indices{1, 2, 3, 0, 1, 2};
    struct Command {
        uint32_t IndexCount{};
        uint32_t InstanceCount{};
        uint32_t FirstIndex{};
        int32_t BaseVertex{};
        uint32_t BaseInstance{};
    };
    const std::vector<Command> drawCommands{{3, 1, 0, 0, 0}, {3, 0, 3, 0, 0}};
    GpuBuffer vertices{Device(), GpuBufferUsage::Vertex};
    vertices.SetData(corners);
    GpuBuffer indexBuffer{Device(), GpuBufferUsage::Index};
    indexBuffer.SetData(indices);
    GpuBuffer commandBuffer{Device(), GpuBufferUsage::Indirect};
    commandBuffer.SetData(drawCommands);
    const GpuImage image{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(image);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
    commands.Use(pipeline);
    commands.BindVertexBuffer(0, vertices);
    commands.BindIndexBuffer(indexBuffer);
    commands.SetPushConstants(DrawConstants{.Color = {1.f, 1.f, 1.f, 1.f}});
    commands.DrawIndexedIndirect(commandBuffer, 0, 2);
    EXPECT_EQ(ReadTexels(image)[4 * Size + 4], (Texel{255, 255, 255, 255}));
}

TEST_F(GpuDrawTest, WhatAComputeShaderWroteIsDrawnWithoutAnyoneSayingSo) {
    auto compute{GpuPipeline::Compute(Device(), ShaderFile("WriteCorners.comp.spv"))};
    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("FromBuffer.vert.spv"), ShaderFile("SolidColor.frag.spv"), {.ColorFormats = {ColorFormat}})};
    const GpuBuffer corners{Device(), GpuBufferUsage::Storage, 3 * 4 * sizeof(float)};
    const GpuImage image{Device(), ColorSpec()};
    auto& commands{Device().GetCommands()};
    Target(image);
    commands.ClearRenderTarget(ClearTo(0.f, 0.f, 0.f, 1.f));
    commands.BindStorageBuffer(0, corners);
    commands.Use(compute);
    commands.Dispatch(1);
    commands.Use(pipeline);
    commands.SetPushConstants(DrawConstants{.Color = {1.f, 1.f, 1.f, 1.f}});
    commands.Draw(3);
    EXPECT_EQ(ReadTexels(image)[4 * Size + 4], (Texel{255, 255, 255, 255}));
}

TEST_F(GpuDrawTest, AnImageIsBlittedToAnotherOfAnotherSize) {
    const GpuImage source{Device(), ColorSpec(2, 2)};
    const GpuImage target{Device(), {.Width = 8, .Height = 4, .Format = GpuFormat::BGRA8, .MipLevels = 1, .Usage = GpuImageUsage::Sampled}};
    auto& commands{Device().GetCommands()};
    Target(source);
    commands.ClearRenderTarget(ClearTo(1.f, 0.f, 0.f, 1.f));
    commands.Blit(source, target);
    // Red in a format of the order blue, green, red: the same color.
    for (const auto& texel : ReadTexels(target)) {
        EXPECT_EQ(texel, (Texel{0, 0, 255, 255})) << "as it is stored: blue, green, red, alpha";
    }
}
