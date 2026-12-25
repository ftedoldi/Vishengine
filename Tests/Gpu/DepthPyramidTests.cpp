#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Paths.h"
#include "Rendering/DepthPyramid.h"
#include "Rendering/PipelineSet.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Support/GpuTest.h"

#include <glm/glm.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <random>
#include <span>
#include <vector>

namespace {

// Depths in rows from the first, each texel with some samples.
struct Depths {
    glm::ivec2 Size{};
    int Samples{1};
    std::vector<float> Values{};

    // The farthest in a part of the image, given from 0 to 1.
    [[nodiscard]] float FindFarthest(const glm::vec2 begin, const glm::vec2 end) const {
        const glm::ivec2 first{glm::floor(begin * glm::vec2{Size} + 1e-3f)};
        const glm::ivec2 last{glm::ceil(end * glm::vec2{Size} - 1e-3f)};
        float farthest{VE::DepthRange::NearestDepth};
        for (int y{first.y}; y < last.y; ++y) {
            for (int i{Samples * (y * Size.x + first.x)}; i < Samples * (y * Size.x + last.x); ++i) {
                farthest = std::min(farthest, Values[static_cast<std::size_t>(i)]);
            }
        }
        return farthest;
    }
};

class DepthPyramidTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (!IsSkipped()) {
            Pipelines = std::make_unique<PipelineSet>(Device(), Paths::GetSpirvDirectory());
        }
    }

    // Each texel of each level has the farthest of all that is under it.
    static void ExpectFarthest(const DepthPyramid& pyramid, const Depths& depths) {
        const auto& levels{pyramid.GetImage()};
        EXPECT_LT(levels.GetWidth(), std::max(2, depths.Size.x));
        EXPECT_LT(levels.GetHeight(), std::max(2, depths.Size.y));
        for (uint32_t level{0}; level < levels.GetMipLevels(); ++level) {
            const auto texels{ReadLevel(levels, level)};
            const glm::ivec2 size{std::max(1u, levels.GetWidth() >> level), std::max(1u, levels.GetHeight() >> level)};
            ASSERT_EQ(texels.size(), static_cast<std::size_t>(size.x * size.y));
            int wrong{0};
            for (int y{0}; y < size.y; ++y) {
                for (int x{0}; x < size.x; ++x) {
                    const glm::vec2 texel{x, y};
                    wrong += texels[static_cast<std::size_t>(y * size.x + x)] != depths.FindFarthest(texel / glm::vec2{size}, (texel + 1.f) / glm::vec2{size}) ? 1 : 0;
                }
            }
            EXPECT_EQ(wrong, 0) << "level " << level << " of " << size.x << " x " << size.y;
        }
    }

    std::unique_ptr<PipelineSet> Pipelines{};
};

}

TEST_F(DepthPyramidTest, EachTexelHasTheFarthestOfTheDepthsUnderIt) {
    std::mt19937 random{11};
    std::uniform_real_distribution<float> depth{0.f, 1.f};
    DepthPyramid pyramid{Device()};
    // Powers of two, one more and one less, and sides that are far from each other: always the same pyramid.
    for (const glm::ivec2 size : {glm::ivec2{64, 64}, {65, 63}, {200, 90}, {611, 405}, {1, 1}, {2, 1}, {300, 3}, {5, 128}}) {
        Depths depths{.Size = size, .Values = std::vector<float>(static_cast<std::size_t>(size.x * size.y))};
        std::ranges::generate(depths.Values, [&] { return depth(random); });
        const GpuImage image{Device(), {.Width = static_cast<uint32_t>(size.x), .Height = static_cast<uint32_t>(size.y), .Format = GpuFormat::Depth32,
                                        .Usage = GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment}};
        Device().GetCommands().Update(image, 0, std::as_bytes(std::span{depths.Values}));
        pyramid.Build(image, *Pipelines);
        ExpectFarthest(pyramid, depths);
    }
}

TEST_F(DepthPyramidTest, EverySampleOfATexelCounts) {
    constexpr glm::ivec2 size{150, 70};
    const GpuImage image{Device(), {.Width = size.x, .Height = size.y, .Format = GpuFormat::Depth32, .Usage = GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment,
                                    .Samples = VE::Scene::SampleCount}};
    // Triangles at different depths, whose edges leave only some samples of a texel behind.
    std::mt19937 random{5};
    std::uniform_real_distribution<float> place{-1.f, 1.f};
    std::vector<glm::vec3> vertices(60);
    for (auto i{0uz}; i < vertices.size(); ++i) {
        vertices[i] = {place(random), place(random), 0.1f + 0.8f * static_cast<float>(i / 3) / 20.f};
    }
    GpuBuffer buffer{Device(), GpuBufferUsage::Vertex};
    buffer.SetData(vertices);
    auto pipeline{GpuPipeline::Graphics(Device(), ShaderFile("Positions.vert.spv"), Paths::GetSpirvDirectory() / "EmptyFragment.spv",
                                        {.VertexBuffers = {GpuVertexFormat::Float3}, .DepthFormat = GpuFormat::Depth32, .Samples = VE::Scene::SampleCount})};
    auto& commands{Device().GetCommands()};
    commands.SetRenderTarget({}, &image);
    commands.ClearRenderTarget({.Depth = VE::DepthRange::FarthestDepth});
    commands.Use(pipeline);
    commands.BindVertexBuffer(0, buffer);
    commands.SetCullBackFaces(false);
    commands.Draw(static_cast<uint32_t>(vertices.size()));
    commands.SetCullBackFaces(true);

    Depths depths{.Size = size, .Samples = VE::Scene::SampleCount, .Values = std::vector<float>(static_cast<std::size_t>(size.x * size.y) * VE::Scene::SampleCount)};
    const GpuBuffer samples{Device(), GpuBufferUsage::Storage, depths.Values.size() * sizeof(float)};
    auto copy{GpuPipeline::Compute(Device(), ShaderFile("CopySamples.comp.spv"))};
    commands.Use(copy);
    commands.BindTexture(VE::Bindings::TextureDiffuseBinding, image, Device().GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest}));
    commands.BindStorageBuffer(0, samples);
    commands.Dispatch(size.x, size.y);
    samples.Read(0, depths.Values);
    // Otherwise it would prove nothing.
    int mixed{0};
    for (auto i{0uz}; i < depths.Values.size(); i += 4) {
        mixed += std::ranges::minmax(std::span{depths.Values}.subspan(i, 4)).min != std::ranges::minmax(std::span{depths.Values}.subspan(i, 4)).max ? 1 : 0;
    }
    ASSERT_GT(mixed, 300);

    DepthPyramid pyramid{Device()};
    pyramid.Build(image, *Pipelines);
    ExpectFarthest(pyramid, depths);
}

TEST_F(DepthPyramidTest, WhereNothingIsDrawnNothingIsHidden) {
    const GpuImage image{Device(), {.Width = 40, .Height = 40, .Format = GpuFormat::Depth32, .Usage = GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment}};
    auto& commands{Device().GetCommands()};
    commands.SetRenderTarget({}, &image);
    commands.ClearRenderTarget({.Depth = VE::DepthRange::FarthestDepth});
    DepthPyramid pyramid{Device()};
    pyramid.Build(image, *Pipelines);
    const auto last{pyramid.GetImage().GetMipLevels() - 1};
    EXPECT_EQ(ReadLevel(pyramid.GetImage(), last), std::vector{VE::DepthRange::FarthestDepth});
}
