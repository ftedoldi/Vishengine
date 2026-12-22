#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"

#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

/// @brief The images of a framebuffer, by their formats. The shaders can read each of them.
struct FramebufferSpec {
    /// @brief In texels.
    int32_t Width{};
    int32_t Height{};
    std::vector<GpuFormat> ColorFormats{};
    std::optional<GpuFormat> DepthFormat{};
    glm::vec4 ClearColor{0.1f, 0.1f, 0.1f, 1.0f};
    /// @brief False for a size that stays, as the one of a shadow map: Resize() does nothing.
    bool ResizableWithViewport{true};
};

/// @brief The images that a view is drawn on, with y up. They are stored from their top row.
class Framebuffer {
public:
    Framebuffer(GpuDevice& device, FramebufferSpec spec);

    Framebuffer(const Framebuffer&) = delete("owns images of the GPU");

    Framebuffer& operator=(const Framebuffer&) = delete("owns images of the GPU");

    Framebuffer(Framebuffer&&) = delete("it is kept by its address");

    Framebuffer& operator=(Framebuffer&&) = delete("it is kept by its address");

#pragma region Binding

    /// @brief The next draws are on it, and it is cleared: the color to the one of the spec, the depth to the farthest.
    void Bind() const;

    void BindWithoutClearing() const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] const GpuImage& GetColorImage(std::size_t index = 0) const;

    /// @pre The spec has a depth format.
    [[nodiscard]] const GpuImage& GetDepthImage() const;

#pragma endregion

    /// @brief Makes its images again with another size. What was drawn is lost.
    void Resize(int32_t width, int32_t height);

    /// @brief Copies the first color image to the whole image of a window.
    void PresentToWindow(const GpuImage& windowImage) const;

private:
    void _makeImages();

    GpuDevice& _device;

    FramebufferSpec _spec{};

    std::vector<GpuImage> _colorImages{};

    // Empty without a depth format.
    GpuImage _depthImage{};
};
