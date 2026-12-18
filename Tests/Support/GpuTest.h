#pragma once

#include "Platform/GpuDevice.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

class GpuBuffer;
class GpuImage;

// A texel of a 4-channel image of 8 bits.
using Texel = std::array<uint8_t, 4>;

// Gives every test the one GpuDevice of the test program, without a window. The test fails if the Vulkan validation layer says anything
// while it runs, and everything it sent to the GPU is done when it ends.
class GpuTest : public testing::Test {
protected:
    // Skips the test when there is no GPU that can run the engine (fails if VISHENGINE_REQUIRE_GPU=1).
    void SetUp() override;

    void TearDown() override;

    [[nodiscard]] bool HasGpu() const;

    [[nodiscard]] static GpuDevice& Device();

    // The test shaders that glslc compiled when the tests were built: Tests/Shaders.
    [[nodiscard]] static std::filesystem::path ShaderFile(std::string_view name);

    // Reads words back from a buffer.
    [[nodiscard]] static std::vector<uint32_t> ReadWords(const GpuBuffer& buffer, std::size_t count);

    // A buffer of the words, for the shaders to read and write.
    [[nodiscard]] static GpuBuffer MakeWords(std::span<const uint32_t> words);

    // The texels of an image of 4 channels of 8 bits, the rows from the top one.
    [[nodiscard]] static std::vector<Texel> ReadTexels(const GpuImage& image);
};
