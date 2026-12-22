// What the CPU reads back of the GPU: the reads that wait, of buffers and images, and GpuReadRequest, which does not.

#include "Platform/Gpu/GpuFormat.h"
#include "Support/GpuTest.h"

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuReadRequest.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <gmock/gmock.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <thread>
#include <vector>

using testing::ElementsAre;
using testing::IsEmpty;

namespace {

struct CountConstants {
    uint32_t Count{};
};

constexpr uint32_t Words{64};

// Asks until the GPU has made the copy of a request that was sent; false if it takes more than five seconds.
bool WaitUntilReady(const GpuReadRequest& request) {
    const auto end{std::chrono::steady_clock::now() + std::chrono::seconds{5}};
    while (!request.IsReady()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::yield();
    }
    return true;
}

// A 2 by 2 image that holds these texels, the first of them the one at the top left.
GpuImage MakeImage(GpuDevice& device, const GpuFormat format, const GpuImageUsage usage, const std::span<const std::byte> texels) {
    GpuImage image{device, {.Width = 2, .Height = 2, .Format = format, .MipLevels = 1, .Usage = usage}};
    device.GetCommands().Update(image, 0, texels);
    return image;
}

}

class GpuReadTest : public GpuTest {};

#pragma region Reads that wait

TEST_F(GpuReadTest, ReadsFromAnElementOn) {
    const auto buffer{MakeWords(std::array<uint32_t, 5>{10, 20, 30, 40, 50})};
    std::array<uint32_t, 3> numbers{};
    Device().GetCommands().Read(buffer, 2 * sizeof(uint32_t), std::as_writable_bytes(std::span{numbers}));
    EXPECT_THAT(numbers, ElementsAre(30u, 40u, 50u));
}

TEST_F(GpuReadTest, ReadsNothingWhenAskedForNothing) {
    const auto buffer{MakeWords(std::array<uint32_t, 1>{1})};
    std::vector<uint32_t> numbers{};
    Device().GetCommands().Read(buffer, 0, std::as_writable_bytes(std::span{numbers}));
    EXPECT_THAT(numbers, IsEmpty());
}

TEST_F(GpuReadTest, ReadsTheFirstTexelOfAnUnsignedIntegerImage) {
    constexpr std::array<uint32_t, 4> texels{7, 8, 9, 10};
    const auto image{MakeImage(Device(), GpuFormat::R32UInt, GpuImageUsage::Sampled, std::as_bytes(std::span{texels}))};
    uint32_t texel{};
    Device().GetCommands().ReadImage(image, 0, 0, 1, 1, std::as_writable_bytes(std::span{&texel, 1}));
    EXPECT_EQ(texel, 7u);
}

TEST_F(GpuReadTest, ReadsTheFirstTexelOfADepthImage) {
    constexpr std::array<float, 4> texels{0.25f, 0.5f, 0.75f, 1.f};
    const auto image{MakeImage(Device(), GpuFormat::Depth32, GpuImageUsage::DepthAttachment | GpuImageUsage::Sampled, std::as_bytes(std::span{texels}))};
    float texel{};
    Device().GetCommands().ReadImage(image, 0, 0, 1, 1, std::as_writable_bytes(std::span{&texel, 1}));
    EXPECT_EQ(texel, 0.25f);
}

TEST_F(GpuReadTest, ReadsAPartOfAnImage) {
    constexpr std::array<uint32_t, 4> texels{7, 8, 9, 10};
    const auto image{MakeImage(Device(), GpuFormat::R32UInt, GpuImageUsage::Sampled, std::as_bytes(std::span{texels}))};
    std::array<uint32_t, 2> row{};
    Device().GetCommands().ReadImage(image, 0, 1, 2, 1, std::as_writable_bytes(std::span{row}));
    EXPECT_THAT(row, ElementsAre(9u, 10u)) << "the second row";
}

#pragma endregion

#pragma region A read that does not wait

TEST_F(GpuReadTest, NothingIsPendingBeforeARequest) {
    const GpuReadRequest request{Device()};
    EXPECT_FALSE(request.IsPending());
    EXPECT_FALSE(request.IsReady());
}

TEST_F(GpuReadTest, ARequestIsTakenOnceTheGpuHasMadeIt) {
    const auto buffer{MakeWords(std::array<uint32_t, 4>{10, 20, 30, 40})};
    GpuReadRequest request{Device()};
    request.Request(buffer, 0, 4 * sizeof(uint32_t));
    EXPECT_TRUE(request.IsPending());
    // Sent, not waited for: the GPU gets there when it gets there.
    Device().Submit();
    ASSERT_TRUE(WaitUntilReady(request));

    std::array<uint32_t, 4> numbers{};
    request.Take(std::span{numbers});
    EXPECT_THAT(numbers, ElementsAre(10u, 20u, 30u, 40u));
    EXPECT_FALSE(request.IsPending());
    EXPECT_FALSE(request.IsReady());
}

TEST_F(GpuReadTest, ARequestIsNotReadyWhileItsCommandsAreNotSent) {
    const auto buffer{MakeWords(std::array<uint32_t, 1>{1})};
    GpuReadRequest request{Device()};
    request.Request(buffer, 0, sizeof(uint32_t));
    EXPECT_FALSE(request.IsReady());
    Device().FlushAndWait();
    EXPECT_TRUE(request.IsReady());
    std::array<uint32_t, 1> numbers{};
    request.Take(std::span{numbers});
}

TEST_F(GpuReadTest, ARequestHoldsWhatTheBufferHeldWhenItWasMade) {
    const auto buffer{MakeWords(std::array<uint32_t, 2>{1, 2})};
    GpuReadRequest request{Device()};
    request.Request(buffer, 0, 2 * sizeof(uint32_t));
    constexpr std::array<uint32_t, 2> later{100, 200};
    buffer.Update(0, std::span{later});

    std::array<uint32_t, 2> numbers{};
    request.Take(std::span{numbers});
    EXPECT_THAT(numbers, ElementsAre(1u, 2u));
    EXPECT_THAT(ReadWords(buffer, 2), ElementsAre(100u, 200u));
}

TEST_F(GpuReadTest, ARequestOfWhatAShaderWroteIsTakenWithoutWaitingFirst) {
    auto pipeline{GpuPipeline::Compute(Device(), ShaderFile("AddOne.comp.spv"))};
    const auto buffer{MakeWords(std::vector<uint32_t>(Words, 4u))};
    auto& commands{Device().GetCommands()};
    commands.Use(pipeline);
    commands.BindStorageBuffer(VE::Bindings::ParticlePositionBinding, buffer);
    commands.SetPushConstants(CountConstants{.Count = Words});
    commands.Dispatch(1);

    GpuReadRequest request{Device()};
    request.Request(buffer, 0, Words * sizeof(uint32_t));
    // Not asked if it is ready: Take waits.
    std::vector<uint32_t> numbers(Words);
    request.Take(std::span{numbers});
    EXPECT_EQ(numbers, std::vector<uint32_t>(Words, 5u));
}

TEST_F(GpuReadTest, AnotherRequestCanBeMadeAfterATakeAndCanBeLarger) {
    const auto buffer{MakeWords(std::array<uint32_t, 4>{1, 2, 3, 4})};
    GpuReadRequest request{Device()};
    request.Request(buffer, 0, 1 * sizeof(uint32_t));
    std::array<uint32_t, 1> first{};
    request.Take(std::span{first});
    EXPECT_THAT(first, ElementsAre(1u));

    request.Request(buffer, 1 * sizeof(uint32_t), 3 * sizeof(uint32_t));
    std::array<uint32_t, 3> second{};
    request.Take(std::span{second});
    EXPECT_THAT(second, ElementsAre(2u, 3u, 4u));
}

#pragma endregion
