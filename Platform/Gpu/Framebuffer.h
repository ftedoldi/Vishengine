#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

/**
 * \brief The size and the images of a framebuffer. The shaders can read each of the images.
 */
struct FramebufferSpec {
    /**
     * \brief The width of the images, in texels.
     */
    int32_t Width{};

    /**
     * \brief The height of the images, in texels.
     */
    int32_t Height{};

    /**
     * \brief The formats of the images of colors, at most VE::Gpu::MaxColorImages.
     */
    std::vector<GpuFormat> ColorFormats{};

    /**
     * \brief The format of the image of depths. None for a framebuffer without one.
     */
    std::optional<GpuFormat> DepthFormat{};

    /**
     * \brief What the images of colors are cleared to, as their texels hold it.
     */
    glm::vec4 ClearColor{0.1f, 0.1f, 0.1f, 1.0f};

    /**
     * \brief Whether the framebuffer can be resized. False for a size that stays, such as the one of a shadow map.
     */
    bool ResizableWithViewport{true};

    /**
     * \brief How many samples each texel of the images has: 1 or 4, as GpuImageSpec::Samples.
     */
    uint32_t Samples{1};
};

/**
 * \brief The images that a view is drawn on, with y up. The first row of each is the one at the top.
 */
class Framebuffer {
public:
    /**
     * \brief Makes the images, whose contents are undefined.
     * \param device The GPU device. It outlives the framebuffer.
     * \param spec The size and the formats of the images.
     */
    Framebuffer(GpuDevice& device, FramebufferSpec spec);

    Framebuffer(const Framebuffer&) = delete("owns images of the GPU");

    Framebuffer& operator=(const Framebuffer&) = delete("owns images of the GPU");

    Framebuffer(Framebuffer&&) = delete("it is kept by its address");

    Framebuffer& operator=(Framebuffer&&) = delete("it is kept by its address");

#pragma region Binding

    /**
     * \brief Makes the next draws go on all of the framebuffer, and clears it: the color to the one of the spec, the
     *  depth to the farthest.
     */
    void Bind() const;

    /**
     * \brief Makes the next draws go on all of the framebuffer, over what is already there.
     */
    void BindWithoutClearing() const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells how many images of colors there are.
     * \return The number of formats of colors of the spec.
     */
    [[nodiscard]] std::size_t GetColorImageCount() const;

    /**
     * \brief Gives an image of colors.
     * \param index The place of the image among the formats of colors of the spec.
     * \return The image, valid until the framebuffer is resized.
     */
    [[nodiscard]] const GpuImage& GetColorImage(std::size_t index = 0) const;

    /**
     * \brief Gives the image of depths. The spec must have a format for it.
     * \return The image, valid until the framebuffer is resized.
     */
    [[nodiscard]] const GpuImage& GetDepthImage() const;

    /**
     * \brief Tells how large the images are.
     * \return The width and the height, in texels.
     */
    [[nodiscard]] glm::ivec2 GetSize() const;

    /**
     * \brief Tells what the images of colors are cleared to.
     * \return The color, as the description says.
     */
    [[nodiscard]] glm::vec4 GetClearColor() const;

#pragma endregion

    /**
     * \brief Gives the images another size, and loses what was drawn. Nothing changes when the spec keeps the size, or
     *  when the new one is not positive.
     * \param width The new width, in texels.
     * \param height The new height, in texels.
     */
    void Resize(int32_t width, int32_t height);

    /**
     * \brief Copies the first image of colors to the whole image of a window.
     * \param windowImage The image of the window, which may have another size.
     */
    void PresentToWindow(const GpuImage& windowImage) const;

private:
    void _makeImages();

    GpuDevice& _device;

    FramebufferSpec _spec{};

    std::vector<GpuImage> _colorImages{};

    // Empty without a depth format.
    GpuImage _depthImage{};
};
