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

/**
 * \brief A texel of an image with 4 channels of 8 bits.
 */
using Texel = std::array<uint8_t, 4>;

/**
 * \brief A color with 4 channels of 8 bits, as the tests compare it.
 */
struct Pixel {
    uint8_t R{};
    uint8_t G{};
    uint8_t B{};
    uint8_t A{};

    bool operator==(const Pixel&) const = default;
};

/**
 * \brief Prints a color for the message of an assertion.
 * \param pixel The color to print.
 * \param os Where to print it.
 */
void PrintTo(const Pixel& pixel, std::ostream* os);

/**
 * \brief An image read back from the GPU, row after row.
 */
struct PixelImage {
    int Width{};
    int Height{};
    std::vector<Pixel> Pixels{};

#pragma region Queries

    /**
     * \brief Gives a pixel of the image.
     * \param x The column of the pixel.
     * \param y The row of the pixel, in the order the image was read in.
     * \return The pixel. It is valid as long as the image.
     */
    [[nodiscard]] const Pixel& At(int x, int y) const;

    /**
     * \brief Gives the pixel in the middle of the image.
     * \return The pixel. It is valid as long as the image.
     */
    [[nodiscard]] const Pixel& Center() const;

    /**
     * \brief Counts the pixels that a test accepts.
     * \tparam Predicate A callable that takes a pixel and tells whether it counts.
     * \param predicate Tells whether a pixel counts.
     * \return How many pixels were accepted.
     */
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

/**
 * \brief Gives a test the GPU device of the program, without a window. The test fails if the validation of Vulkan says
 *  anything while it runs.
 */
class GpuTest : public testing::Test {
protected:

    /**
     * \brief Skips the test when no GPU can run the engine, or fails it when the environment requires one.
     */
    void SetUp() override;

    /**
     * \brief Waits for all that the test sent to the GPU, and fails the test if the validation of Vulkan said
     *  anything.
     */
    void TearDown() override;

    /**
     * \brief Tells whether there is a GPU that can run the engine.
     * \return Whether the tests have a device.
     */
    [[nodiscard]] static bool HasGpu();

    /**
     * \brief Gives the device that the tests share.
     * \return The device. There must be a GPU.
     */
    [[nodiscard]] static GpuDevice& Device();

    /**
     * \brief Finds a shader that was compiled for the tests.
     * \param name The name of the compiled file.
     * \return The path of the file.
     */
    [[nodiscard]] static std::filesystem::path ShaderFile(std::string_view name);

    /**
     * \brief Reads the beginning of a buffer as numbers. It waits for the GPU.
     * \param buffer The buffer to read.
     * \param count How many numbers to read.
     * \return The numbers.
     */
    [[nodiscard]] static std::vector<uint32_t> ReadWords(const GpuBuffer& buffer, std::size_t count);

    /**
     * \brief Makes a buffer of numbers that the shaders can read and write.
     * \param words The numbers it holds.
     * \return The buffer.
     */
    [[nodiscard]] static GpuBuffer MakeWords(std::span<const uint32_t> words);

    /**
     * \brief Reads an image with 4 channels of 8 bits, row after row from the top. It waits for the GPU.
     * \param image The image to read.
     * \param device The device that the image was made on.
     * \return The texels.
     */
    [[nodiscard]] static std::vector<Texel> ReadTexels(const GpuImage& image, GpuDevice& device = Device());

    /**
     * \brief Reads an image that was drawn with y up, row after row from the bottom. It waits for the GPU.
     * \param image The image to read, with 4 channels of 8 bits.
     * \param device The device that the image was made on.
     * \return The pixels, with row 0 at the bottom.
     */
    [[nodiscard]] static PixelImage ReadPixels(const GpuImage& image, GpuDevice& device = Device());

    /**
     * \brief Reads an image as it is stored, row after row from the top. It waits for the GPU.
     * \param image The image to read, with 4 channels of 8 bits.
     * \param device The device that the image was made on.
     * \return The pixels, with row 0 at the top.
     */
    [[nodiscard]] static PixelImage ReadPixelsFromTop(const GpuImage& image, GpuDevice& device = Device());

    /**
     * \brief Reads an image of depths, row after row from the top. It waits for the GPU.
     * \param image The image to read, with depths of 32 bits.
     * \return The depths.
     */
    [[nodiscard]] static std::vector<float> ReadDepths(const GpuImage& image);

    /**
     * \brief Reads a level of an image with one float in each texel, row after row from the first. It waits for the GPU.
     * \param image The image to read.
     * \param level The level, 0 for the largest one.
     * \return The numbers.
     */
    [[nodiscard]] static std::vector<float> ReadLevel(const GpuImage& image, uint32_t level);
};
