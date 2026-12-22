#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"

#include <gtest/gtest.h>

#include <iosfwd>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

// A texel of a 4-channel image of 8 bits.
using Texel = std::array<uint8_t, 4>;

struct Pixel {
    uint8_t R{};
    uint8_t G{};
    uint8_t B{};
    uint8_t A{};

    bool operator==(const Pixel&) const = default;
};

void PrintTo(const Pixel& pixel, std::ostream* os);

// An image read back from the GPU. Row 0 is the bottom one, as the views of the engine are drawn: y goes up.
struct PixelImage {
    int Width{};
    int Height{};
    std::vector<Pixel> Pixels{};

#pragma region Queries

    [[nodiscard]] const Pixel& At(int x, int y) const;

    [[nodiscard]] const Pixel& Center() const;

    template<typename Predicate>
    [[nodiscard]] int Count(Predicate predicate) const;

#pragma endregion
};

template<typename Predicate>
int PixelImage::Count(Predicate predicate) const {
    int count{0};
    for (const auto& pixel : Pixels) {
        count += predicate(pixel) ? 1 : 0;
    }
    return count;
}

// Gives every test the one GpuDevice of the test program, without a window. The test fails if the Vulkan validation layer says anything
// while it runs, and everything it sent to the GPU is done when it ends.
class GpuTest : public testing::Test {
protected:
    // Skips the test when there is no GPU that can run the engine (fails if VISHENGINE_REQUIRE_GPU=1).
    void SetUp() override;

    void TearDown() override;

    [[nodiscard]] static bool HasGpu();

    [[nodiscard]] static GpuDevice& Device();

    // The test shaders that glslc compiled when the tests were built: Tests/Shaders.
    [[nodiscard]] static std::filesystem::path ShaderFile(std::string_view name);

    // Reads words back from a buffer.
    [[nodiscard]] static std::vector<uint32_t> ReadWords(const GpuBuffer& buffer, std::size_t count);

    // A buffer of the words, for the shaders to read and write.
    [[nodiscard]] static GpuBuffer MakeWords(std::span<const uint32_t> words);

    // The texels of an image of 4 channels of 8 bits, the rows from the top one.
    // device: the one that the image was made on.
    [[nodiscard]] static std::vector<Texel> ReadTexels(const GpuImage& image, GpuDevice& device = Device());

    // The same, with the rows from the bottom one: for what is drawn with y up.
    [[nodiscard]] static PixelImage ReadPixels(const GpuImage& image, GpuDevice& device = Device());

    // The same, with the rows as they are stored: the first is the top row of a picture.
    [[nodiscard]] static PixelImage ReadPixelsFromTop(const GpuImage& image, GpuDevice& device = Device());

    // The depths of an image of a depth format of 32 bits, the rows from the top one.
    [[nodiscard]] static std::vector<float> ReadDepths(const GpuImage& image);
};
