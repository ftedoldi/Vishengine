#include "Support/OpenGLTest.h"
#include "Support/TempDirectory.h"

#include "Platform/GlBuffer.h"
#include "Platform/GpuReadback.h"
#include "Shaders/Shader.h"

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

GlBuffer MakeBuffer(const std::span<const uint32_t> numbers) {
    auto buffer{GlBuffer::Create()};
    glNamedBufferData(buffer.GetId(), static_cast<GLsizeiptr>(numbers.size_bytes()), numbers.data(), GL_DYNAMIC_DRAW);
    return buffer;
}

// Asks until the GPU has made the copy; false if it takes more than five seconds.
bool WaitUntilReady(const GpuReadback& readback) {
    const auto end{std::chrono::steady_clock::now() + std::chrono::seconds{5}};
    while (!readback.IsReady()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::yield();
    }
    return true;
}

// A texture of 2 by 2 texels, with these in the order of OpenGL: the first is the lower left one.
uint32_t MakeTexture(const GLenum internalFormat, const GLenum format, const GLenum type, const void* const texels) {
    GLuint texture{};
    glCreateTextures(GL_TEXTURE_2D, 1, &texture);
    glTextureStorage2D(texture, 1, internalFormat, 2, 2);
    glTextureSubImage2D(texture, 0, 0, 0, 2, 2, format, type, texels);
    return texture;
}

}

class GpuReadbackTest : public OpenGLTest {
protected:
    TempDirectory Directory{};
};

#pragma region Reads that wait

TEST_F(GpuReadbackTest, ReadsWhatABufferHolds) {
    const auto buffer{MakeBuffer(std::array<uint32_t, 4>{10, 20, 30, 40})};
    std::array<uint32_t, 4> numbers{};
    GpuReadback::ReadBuffer(buffer, 0, std::span{numbers});
    EXPECT_THAT(numbers, ElementsAre(10u, 20u, 30u, 40u));
}

TEST_F(GpuReadbackTest, ReadsFromAnElementOn) {
    const auto buffer{MakeBuffer(std::array<uint32_t, 5>{10, 20, 30, 40, 50})};
    std::array<uint32_t, 3> numbers{};
    GpuReadback::ReadBuffer(buffer, 2, std::span{numbers});
    EXPECT_THAT(numbers, ElementsAre(30u, 40u, 50u));
}

TEST_F(GpuReadbackTest, ReadsNothingWhenAskedForNothing) {
    const auto buffer{MakeBuffer(std::array<uint32_t, 1>{1})};
    std::vector<uint32_t> numbers{};
    GpuReadback::ReadBuffer(buffer, 0, std::span{numbers});
    EXPECT_THAT(numbers, IsEmpty());
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(GpuReadbackTest, ReadsWhatAShaderWroteWithoutABarrierOfItsOwn) {
    const Shader shader{Directory.Write("compute.glsl", R"(#version 460 core
layout (local_size_x = 64) in;
layout (std430, binding = 0) buffer Output { uint results[]; };
void main() { results[gl_GlobalInvocationID.x] = 3u * gl_GlobalInvocationID.x; }
)")};
    auto buffer{GlBuffer::Create()};
    glNamedBufferData(buffer.GetId(), 64 * sizeof(uint32_t), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer.GetId());
    shader.UseProgram();
    glDispatchCompute(1, 1, 1);

    std::vector<uint32_t> numbers(64);
    GpuReadback::ReadBuffer(buffer, 0, std::span{numbers});
    for (uint32_t i{0}; i < numbers.size(); ++i) {
        ASSERT_EQ(numbers[i], 3 * i) << i;
    }
}

TEST_F(GpuReadbackTest, ReadsTheFirstTexelOfAnUnsignedIntegerTexture) {
    constexpr std::array<uint32_t, 4> texels{7, 8, 9, 10};
    auto texture{MakeTexture(GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, texels.data())};
    EXPECT_EQ(GpuReadback::ReadTexel<uint32_t>(texture, GpuReadback::TexelFormat::UnsignedInteger), 7u);
    glDeleteTextures(1, &texture);
}

TEST_F(GpuReadbackTest, ReadsTheFirstTexelOfADepthTexture) {
    constexpr std::array<float, 4> texels{0.25f, 0.5f, 0.75f, 1.f};
    auto texture{MakeTexture(GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, texels.data())};
    EXPECT_EQ(GpuReadback::ReadTexel<float>(texture, GpuReadback::TexelFormat::Depth), 0.25f);
    glDeleteTextures(1, &texture);
}

#pragma endregion

#pragma region A read that does not wait

TEST_F(GpuReadbackTest, NothingIsPendingBeforeARequest) {
    const GpuReadback readback{};
    EXPECT_FALSE(readback.IsPending());
    EXPECT_FALSE(readback.IsReady());
}

TEST_F(GpuReadbackTest, ARequestIsTakenOnceTheGpuHasMadeIt) {
    const auto buffer{MakeBuffer(std::array<uint32_t, 4>{10, 20, 30, 40})};
    GpuReadback readback{};
    readback.Request(buffer, 0, 4 * sizeof(uint32_t));
    EXPECT_TRUE(readback.IsPending());
    ASSERT_TRUE(WaitUntilReady(readback));

    std::array<uint32_t, 4> numbers{};
    readback.Take(std::span{numbers});
    EXPECT_THAT(numbers, ElementsAre(10u, 20u, 30u, 40u));
    EXPECT_FALSE(readback.IsPending());
    EXPECT_FALSE(readback.IsReady());
}

TEST_F(GpuReadbackTest, ARequestHoldsWhatTheBufferHeldWhenItWasMade) {
    const auto buffer{MakeBuffer(std::array<uint32_t, 2>{1, 2})};
    GpuReadback readback{};
    readback.Request(buffer, 0, 2 * sizeof(uint32_t));
    constexpr std::array<uint32_t, 2> later{100, 200};
    glNamedBufferSubData(buffer.GetId(), 0, sizeof(later), later.data());

    std::array<uint32_t, 2> numbers{};
    readback.Take(std::span{numbers});
    EXPECT_THAT(numbers, ElementsAre(1u, 2u));
}

TEST_F(GpuReadbackTest, ARequestOfWhatAShaderWroteIsTakenWithoutWaitingFirst) {
    const Shader shader{Directory.Write("compute.glsl", R"(#version 460 core
layout (local_size_x = 64) in;
layout (std430, binding = 0) buffer Output { uint results[]; };
void main() { results[gl_GlobalInvocationID.x] = gl_GlobalInvocationID.x + 5u; }
)")};
    auto buffer{GlBuffer::Create()};
    glNamedBufferData(buffer.GetId(), 64 * sizeof(uint32_t), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer.GetId());
    shader.UseProgram();
    glDispatchCompute(1, 1, 1);

    GpuReadback readback{};
    readback.Request(buffer, 0, 64 * sizeof(uint32_t));
    // Not asked if it is ready: Take waits.
    std::vector<uint32_t> numbers(64);
    readback.Take(std::span{numbers});
    for (uint32_t i{0}; i < numbers.size(); ++i) {
        ASSERT_EQ(numbers[i], i + 5) << i;
    }
}

TEST_F(GpuReadbackTest, AnotherRequestCanBeMadeAfterATakeAndCanBeLarger) {
    const auto buffer{MakeBuffer(std::array<uint32_t, 4>{1, 2, 3, 4})};
    GpuReadback readback{};
    readback.Request(buffer, 0, 1 * sizeof(uint32_t));
    std::array<uint32_t, 1> first{};
    readback.Take(std::span{first});
    EXPECT_THAT(first, ElementsAre(1u));

    readback.Request(buffer, 1 * sizeof(uint32_t), 3 * sizeof(uint32_t));
    std::array<uint32_t, 3> second{};
    readback.Take(std::span{second});
    EXPECT_THAT(second, ElementsAre(2u, 3u, 4u));
}

#pragma endregion
