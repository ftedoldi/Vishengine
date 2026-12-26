#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/GpuStagingMemory.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Support/GpuTest.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <array>
#include <numeric>
#include <random>
#include <span>
#include <vector>

namespace {

struct CountConstants {
    uint32_t Count{};
};

struct ScaleConstants {
    uint32_t Count{};
    uint32_t Factor{};
};

struct LevelConstants {
    int32_t Level{};
};

std::vector<uint32_t> Iota(const uint32_t count, const uint32_t first = 0) {
    std::vector<uint32_t> words(count);
    std::ranges::iota(words, first);
    return words;
}

}

class GpuDeviceTest : public GpuTest {};

TEST_F(GpuDeviceTest, FindsAGpu) {
    EXPECT_NE(Device().GetPhysicalDevice(), VkPhysicalDevice{});
    EXPECT_GE(Device().GetProperties().apiVersion, VK_API_VERSION_1_3);
    EXPECT_GE(Device().GetProperties().limits.maxPushConstantsSize, 128u);
}

TEST_F(GpuDeviceTest, SerialsGoOnWithEverySubmission) {
    auto& device{Device()};
    const auto first{device.GetCurrentSerial()};
    const auto submitted{device.Submit()};
    EXPECT_EQ(submitted, first);
    EXPECT_EQ(device.GetCurrentSerial(), first + 1);
    device.WaitFor(submitted);
    EXPECT_TRUE(device.IsComplete(submitted));
    EXPECT_GE(device.GetCompletedSerial(), submitted);
}

TEST_F(GpuDeviceTest, ARetiredObjectIsDestroyedOnceTheGpuHasPassedIt) {
    auto& device{Device()};
    int destroyed{0};
    device.Retire([&destroyed] { ++destroyed; });
    device.CollectGarbage();
    EXPECT_EQ(destroyed, 0) << "the commands that may use it were not sent";
    device.FlushAndWait();
    EXPECT_EQ(destroyed, 1);
}

TEST_F(GpuDeviceTest, FramesWaitForTheOnesBefore) {
    auto& device{Device()};
    for (uint32_t frame{0}; frame < VE::Gpu::FramesInFlight * 3; ++frame) {
        device.BeginFrame();
        device.EndFrame();
    }
    device.FlushAndWait();
}

TEST_F(GpuDeviceTest, AWriteWaitsForWhatTheSubmissionBeforeReads) {
    constexpr uint32_t count{1u << 16};
    const auto source{MakeWords(Iota(count))};
    const GpuBuffer target{Device(), GpuBufferUsage::Storage, count * sizeof(uint32_t)};
    Device().GetCommands().Copy(source, 0, target, 0, count * sizeof(uint32_t));
    // Sent and not waited for, as a frame is: the GPU may still be copying when the next commands are recorded.
    Device().Submit();
    source.Update(0, std::vector<uint32_t>(count, 9));
    EXPECT_EQ(ReadWords(target, count), Iota(count));
    EXPECT_EQ(ReadWords(source, count), std::vector<uint32_t>(count, 9));
}

TEST_F(GpuDeviceTest, ABufferHoldsWhatItWasGiven) {
    const auto words{Iota(100, 7)};
    const auto buffer{MakeWords(words)};
    EXPECT_EQ(buffer.GetBytes(), words.size() * sizeof(uint32_t));
    EXPECT_EQ(ReadWords(buffer, words.size()), words);
}

TEST_F(GpuDeviceTest, UpdateWritesAPartOfABuffer) {
    const auto buffer{MakeWords(Iota(32))};
    const std::vector<uint32_t> patch{900, 901, 902};
    buffer.Update(10, patch);
    auto expected{Iota(32)};
    std::ranges::copy(patch, expected.begin() + 10);
    EXPECT_EQ(ReadWords(buffer, 32), expected);
}

TEST_F(GpuDeviceTest, AnUpdateTooLargeToBeSentInTheCommandsGoesThroughStagingMemory) {
    constexpr uint32_t count{1u << 20};
    const auto words{Iota(count, 3)};
    const GpuBuffer buffer{Device(), GpuBufferUsage::Storage, count * sizeof(uint32_t)};
    buffer.Update(0, words);
    EXPECT_EQ(ReadWords(buffer, count), words);
}

TEST_F(GpuDeviceTest, ManyLargeUpdatesNeedMoreThanOneChunkOfStagingMemory) {
    constexpr uint32_t count{1u << 20};
    constexpr uint32_t buffersCount{10};
    std::vector<GpuBuffer> buffers{};
    for (uint32_t i{0}; i < buffersCount; ++i) {
        GpuBuffer buffer{Device(), GpuBufferUsage::Storage, count * sizeof(uint32_t)};
        buffer.Update(0, Iota(count, i * 1000));
        buffers.push_back(std::move(buffer));
    }
    for (uint32_t i{0}; i < buffersCount; ++i) {
        EXPECT_EQ(ReadWords(buffers[i], 4), (std::vector<uint32_t>{i * 1000, i * 1000 + 1, i * 1000 + 2, i * 1000 + 3}));
    }
}

TEST_F(GpuDeviceTest, StagingMemoryThatNothingUsesIsFreed) {
    constexpr uint32_t count{1u << 20};
    const GpuBuffer buffer{Device(), GpuBufferUsage::Storage, count * sizeof(uint32_t)};
    buffer.Update(0, Iota(count));
    EXPECT_GT(Device().GetCommands().GetStatistics().StagingBytes, 0u);
    // Submissions that send nothing through it, as the frames after a load.
    for (int submission{0}; submission < 200; ++submission) {
        Device().FlushAndWait();
    }
    EXPECT_EQ(Device().GetCommands().GetStatistics().StagingBytes, 0u);
}

TEST_F(GpuDeviceTest, ALoadLargerThanTheStagingBudgetIsSentInParts) {
    constexpr std::size_t partBytes{VE::Gpu::StagingChunkBytes};
    constexpr std::size_t partCount{2 * VE::Gpu::MaxPendingStagingBytes / partBytes};
    const GpuBuffer buffer{Device(), GpuBufferUsage::Storage, partBytes};
    std::vector<uint32_t> words(partBytes / sizeof(uint32_t));
    std::size_t mostBytes{0};
    for (auto part{0uz}; part < partCount; ++part) {
        std::ranges::fill(words, static_cast<uint32_t>(part));
        buffer.Update(0, words);
        mostBytes = std::max(mostBytes, Device().GetCommands().GetStatistics().StagingBytes);
    }
    EXPECT_LE(mostBytes, VE::Gpu::MaxPendingStagingBytes + partBytes);
    EXPECT_EQ(ReadWords(buffer, 4), std::vector<uint32_t>(4, static_cast<uint32_t>(partCount - 1)));
}

TEST_F(GpuDeviceTest, CopyCopiesAPartOfABufferToAnother) {
    const auto source{MakeWords(Iota(16, 100))};
    const auto target{MakeWords(std::vector<uint32_t>(16, 0))};
    Device().GetCommands().Copy(source, 4 * sizeof(uint32_t), target, 2 * sizeof(uint32_t), 5 * sizeof(uint32_t));
    std::vector<uint32_t> expected(16, 0);
    for (uint32_t i{0}; i < 5; ++i) {
        expected[2 + i] = 104 + i;
    }
    EXPECT_EQ(ReadWords(target, 16), expected);
}

TEST_F(GpuDeviceTest, ClearFillsAPartOfABufferWithAWord) {
    const auto buffer{MakeWords(Iota(16))};
    Device().GetCommands().Clear(buffer, 4 * sizeof(uint32_t), 8 * sizeof(uint32_t), 0xABCD);
    auto expected{Iota(16)};
    std::fill_n(expected.begin() + 4, 8, 0xABCDu);
    EXPECT_EQ(ReadWords(buffer, 16), expected);
}

TEST_F(GpuDeviceTest, AComputeShaderChangesABuffer) {
    constexpr uint32_t count{1000};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    const auto buffer{MakeWords(Iota(count))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(VE::Bindings::ParticlePositionBinding, buffer);
    commands.SetPushConstants(CountConstants{.Count = count});
    commands.DispatchFor(count);
    EXPECT_EQ(ReadWords(buffer, count), Iota(count, 1));
}

TEST_F(GpuDeviceTest, DispatchesOneAfterTheOtherSeeWhatTheOnesBeforeWrote) {
    constexpr uint32_t count{500};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    const auto buffer{MakeWords(Iota(count))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(0, buffer);
    commands.SetPushConstants(CountConstants{.Count = count});
    for (int i{0}; i < 50; ++i) {
        commands.DispatchFor(count);
    }
    EXPECT_EQ(ReadWords(buffer, count), Iota(count, 50));
}

TEST_F(GpuDeviceTest, EachDispatchHasABarrierBeforeIt) {
    constexpr uint32_t count{64};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    const auto buffer{MakeWords(Iota(count))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(0, buffer);
    commands.SetPushConstants(CountConstants{.Count = count});
    commands.Dispatch(1);
    // The validation layer does not see what a shader writes through its descriptors: the rule is counted here.
    const auto barriersBefore{commands.GetStatistics().MemoryBarriers};
    commands.Dispatch(1);
    commands.Dispatch(1);
    EXPECT_EQ(commands.GetStatistics().MemoryBarriers - barriersBefore, 2u);
    EXPECT_EQ(ReadWords(buffer, count), Iota(count, 3));
}

TEST_F(GpuDeviceTest, AComputeShaderWritesEachLevelOfAnImageFromTheOneBefore) {
    constexpr uint32_t width{16};
    constexpr uint32_t height{8};
    constexpr uint32_t levels{4};
    const GpuImage image{Device(), {.Width = width, .Height = height, .Format = GpuFormat::R32Float, .MipLevels = levels, .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage}};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("HalveLevel.comp.spv"))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindTexture(VE::Bindings::TextureDiffuseBinding, image, Device().GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest}));
    for (uint32_t level{0}; level < levels; ++level) {
        commands.BindStorageImage(VE::Bindings::FirstStorageImageBinding, image, level);
        commands.SetPushConstants(LevelConstants{.Level = static_cast<int32_t>(level)});
        commands.Dispatch(width >> level, height >> level);
    }
    // The last texel of each square is the one with the largest number.
    for (uint32_t level{0}; level < levels; ++level) {
        const auto texels{ReadLevel(image, level)};
        const auto side{1u << level};
        ASSERT_EQ(texels.size(), (width >> level) * (height >> level));
        for (std::size_t i{0}; i < texels.size(); ++i) {
            const auto x{(i % (width >> level) + 1) * side - 1};
            const auto y{(i / (width >> level) + 1) * side - 1};
            EXPECT_EQ(texels[i], static_cast<float>(x + 100 * y)) << "level " << level << ", texel " << i;
        }
    }
}

TEST_F(GpuDeviceTest, AnImageThatIsWrittenIsReadBackAndUnboundAsAnyOther) {
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("HalveLevel.comp.spv"))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.SetPushConstants(LevelConstants{.Level = 0});
    for (int i{0}; i < 3; ++i) {
        // It goes while it is bound: the next one takes its place.
        const GpuImage image{Device(), {.Width = 4, .Height = 2, .Format = GpuFormat::R32Float, .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage}};
        commands.BindStorageImage(VE::Bindings::FirstStorageImageBinding, image);
        commands.Dispatch(4, 2);
        std::array<float, 8> texels{};
        commands.ReadImage(image, 0, 0, 4, 2, std::as_writable_bytes(std::span{texels}));
        EXPECT_THAT(texels, testing::ElementsAre(0.f, 1.f, 2.f, 3.f, 100.f, 101.f, 102.f, 103.f));
    }
}

TEST_F(GpuDeviceTest, ACubeMapIsWrittenByComputeAndReadByDirection) {
    constexpr uint32_t size{32};
    const GpuImage cubeMap{Device(), {.Width = size, .Height = size, .Format = GpuFormat::RGBA16Float, .MipLevels = 2, .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage, .IsCube = true}};
    auto write{GpuPipeline::Compute(Device(), ShaderFile("WriteDirections.comp.spv"))};
    auto read{GpuPipeline::Compute(Device(), ShaderFile("ReadDirections.comp.spv"))};
    auto& commands{Device().GetCommands()};
    commands.Use(write);
    for (uint32_t level{0}; level < 2; ++level) {
        commands.BindStorageImage(VE::Bindings::FirstStorageImageBinding, cubeMap, level);
        commands.Dispatch(size >> level, size >> level, 6);
    }
    std::mt19937 random{7};
    std::normal_distribution<float> component{};
    std::vector<glm::vec4> directions{{1.f, 0.f, 0.f, 0.f}, {-1.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, -1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}, {0.f, 0.f, -1.f, 0.f}};
    while (directions.size() < 200) {
        directions.emplace_back(glm::normalize(glm::vec3{component(random), component(random), component(random)}), 0.f);
    }
    const auto look{[&](const int32_t level) {
        GpuBuffer values{Device(), GpuBufferUsage::Storage};
        values.SetData(directions);
        commands.BindStorageBuffer(0, values);
        commands.SetPushConstants(LevelConstants{.Level = level});
        commands.Dispatch(static_cast<uint32_t>(directions.size()));
        std::vector<glm::vec4> found(directions.size());
        values.Read(0, found);
        return found;
    }};
    commands.Use(read);
    commands.BindTexture(VE::Bindings::FirstCubeSamplerBinding, cubeMap, Device().GetSampler({.UsesMipmaps = true}));
    for (int32_t level{0}; level < 2; ++level) {
        const auto found{look(level)};
        for (std::size_t i{0}; i < found.size(); ++i) {
            // Between two texels it is the mean of their directions: the larger they are, the further it is.
            EXPECT_LT(glm::distance(glm::vec3{found[i]}, glm::vec3{directions[i]}), level == 0 ? 0.01f : 0.02f) << "level " << level << ", direction " << i;
        }
    }
    commands.UnbindTexture(VE::Bindings::FirstCubeSamplerBinding);
    EXPECT_THAT(look(0), testing::Each(glm::vec4{0.f})) << "without one, no light comes from anywhere";
}

TEST_F(GpuDeviceTest, ADispatchReadsAnImageThatWasOnlyCleared) {
    // No draw follows the clear: the dispatch must not come before it.
    const GpuImage depth{Device(), {.Width = 4, .Height = 4, .Format = GpuFormat::Depth32, .Usage = GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment}};
    auto& commands{Device().GetCommands()};
    commands.SetRenderTarget({}, &depth);
    commands.ClearRenderTarget({.Depth = 0.25f});
    EXPECT_THAT(ReadLevel(depth, 0), testing::Each(0.25f));
}

TEST_F(GpuDeviceTest, ADispatchReadsWhatAnUpdateWroteBeforeIt) {
    constexpr uint32_t count{256};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("Scale.comp.spv"))};
    const auto source{MakeWords(std::vector<uint32_t>(count, 1))};
    const GpuBuffer target{Device(), GpuBufferUsage::Storage, count * sizeof(uint32_t)};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(0, source);
    commands.BindStorageBuffer(1, target);
    for (uint32_t factor{2}; factor < 6; ++factor) {
        source.Update(0, Iota(count, factor));
        commands.SetPushConstants(ScaleConstants{.Count = count, .Factor = factor});
        commands.DispatchFor(count);
    }
    auto expected{Iota(count, 5)};
    std::ranges::transform(expected, expected.begin(), [](const uint32_t word) { return word * 5; });
    EXPECT_EQ(ReadWords(target, count), expected);
}

TEST_F(GpuDeviceTest, AnUpdateAfterADispatchDoesNotLoseToIt) {
    constexpr uint32_t count{128};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    const auto buffer{MakeWords(Iota(count))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(0, buffer);
    commands.SetPushConstants(CountConstants{.Count = count});
    commands.DispatchFor(count);
    buffer.Update(0, std::vector<uint32_t>(count, 40));
    commands.DispatchFor(count);
    EXPECT_EQ(ReadWords(buffer, count), std::vector<uint32_t>(count, 41));
}

TEST_F(GpuDeviceTest, ABufferThatGetsNewStorageStaysBound) {
    constexpr uint32_t count{64};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    auto buffer{MakeWords(Iota(count))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(0, buffer);
    commands.SetPushConstants(CountConstants{.Count = count});
    commands.Dispatch(1);
    // As glNamedBufferData on a buffer that is bound: another size is another storage.
    const VkBuffer storage{buffer.GetHandle()};
    buffer.SetData(std::vector<uint32_t>(count * 2, 10));
    ASSERT_NE(buffer.GetHandle(), storage);
    commands.Dispatch(1);
    EXPECT_EQ(ReadWords(buffer, count), std::vector<uint32_t>(count, 11));
}

TEST_F(GpuDeviceTest, ABufferThatIsBoundWithoutStorageIsBoundToTheStorageItGets) {
    constexpr uint32_t count{64};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    GpuBuffer buffer{Device(), GpuBufferUsage::Storage};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(0, buffer);
    commands.SetPushConstants(CountConstants{.Count = count});
    buffer.SetData(Iota(count));
    commands.Dispatch(1);
    EXPECT_EQ(ReadWords(buffer, count), Iota(count, 1));

    // The same when its data is taken away, and other data comes.
    buffer.SetData(std::vector<uint32_t>{});
    ASSERT_FALSE(buffer.HasStorage());
    buffer.SetData(Iota(count));
    commands.Dispatch(1);
    EXPECT_EQ(ReadWords(buffer, count), Iota(count, 1));
}

TEST_F(GpuDeviceTest, DataOfTheSameSizeGoesInTheSameStorage) {
    constexpr uint32_t count{64};
    auto buffer{MakeWords(Iota(count))};
    const VkBuffer storage{buffer.GetHandle()};
    buffer.SetData(std::vector<uint32_t>(count, 3));
    EXPECT_EQ(buffer.GetHandle(), storage);
    EXPECT_EQ(ReadWords(buffer, count), std::vector<uint32_t>(count, 3));
}

TEST_F(GpuDeviceTest, ABufferThatIsMovedStaysBound) {
    constexpr uint32_t count{64};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    auto buffer{MakeWords(Iota(count))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(0, buffer);
    commands.SetPushConstants(CountConstants{.Count = count});
    commands.Dispatch(1);
    const GpuBuffer moved{std::move(buffer)};
    commands.Dispatch(1);
    EXPECT_EQ(ReadWords(moved, count), Iota(count, 2));
}

TEST_F(GpuDeviceTest, ABufferThatIsDestroyedWhileBoundDoesNotBreakTheNextDispatch) {
    constexpr uint32_t count{64};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    const auto kept{MakeWords(Iota(count))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.SetPushConstants(CountConstants{.Count = 0});
    {
        const auto doomed{MakeWords(Iota(count))};
        commands.BindStorageBuffer(0, doomed);
        commands.Dispatch(1);
    }
    // Bound to nothing: the shader finds zeros, and writes none (count is 0).
    commands.Dispatch(1);
    commands.BindStorageBuffer(0, kept);
    commands.SetPushConstants(CountConstants{.Count = count});
    commands.Dispatch(1);
    EXPECT_EQ(ReadWords(kept, count), Iota(count, 1));
}

TEST_F(GpuDeviceTest, ManyBuffersCanBeMadeAndFreedWhileTheGpuWorks) {
    constexpr uint32_t count{64};
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.SetPushConstants(CountConstants{.Count = count});
    for (int i{0}; i < 200; ++i) {
        const auto buffer{MakeWords(Iota(count))};
        commands.BindStorageBuffer(0, buffer);
        commands.Dispatch(1);
        if (i % 50 == 49) {
            Device().FlushAndWait();
        }
    }
}
