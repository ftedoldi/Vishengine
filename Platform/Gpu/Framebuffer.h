#pragma once

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"

#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

class GpuDevice;

// An image of a framebuffer, and how the shaders read it. Every one can be read.
struct AttachmentSpec {
    GpuFormat Format{GpuFormat::RGBA8};
    TextureFilter MinFilter{TextureFilter::Linear};
    TextureFilter MagFilter{TextureFilter::Linear};
    TextureWrap WrapS{TextureWrap::ClampToEdge};
    TextureWrap WrapT{TextureWrap::ClampToEdge};
};

struct FramebufferSpec {
    int32_t Width{};
    int32_t Height{};
    int32_t ViewportX{0};
    int32_t ViewportY{0};
    std::vector<AttachmentSpec> ColorAttachments{};
    std::optional<AttachmentSpec> DepthAttachment{};
    glm::vec4 ClearColor{0.1f, 0.1f, 0.1f, 1.0f};
    // When false, Resize() is a no-op — useful for fixed-size targets like shadow maps.
    bool ResizableWithViewport{true};
};

// The images that a view is drawn on. The scene is drawn with y up, and the images are stored from their top row.
class Framebuffer {
public:
    Framebuffer(GpuDevice& device, FramebufferSpec spec);

    Framebuffer(const Framebuffer&) = delete("owns images of the GPU");

    Framebuffer& operator=(const Framebuffer&) = delete("owns images of the GPU");

    Framebuffer(Framebuffer&&) = delete("it is kept by its address");

    Framebuffer& operator=(Framebuffer&&) = delete("it is kept by its address");

#pragma region Binding

    // The next draws are into it, and it is cleared.
    void Bind() const;

    void BindWithoutClearing() const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] const GpuImage& GetColorImage(std::size_t index = 0) const;

    // The image of the depth attachment. It has one.
    [[nodiscard]] const GpuImage& GetDepthImage() const;

    [[nodiscard]] bool HasDepth() const;

    // How the shaders and the editor read an attachment: as its spec says.
    [[nodiscard]] GpuSampler GetColorSampler(std::size_t index = 0) const;

    [[nodiscard]] GpuSampler GetDepthSampler() const;

#pragma endregion

    void Resize(int32_t width, int32_t height);

    // Copies the first color attachment to the whole image of a window.
    void PresentToWindow(const GpuImage& windowImage) const;

private:
    void _createAttachments();

    GpuDevice& _device;

    FramebufferSpec _spec{};

    std::vector<GpuImage> _colorAttachments{};

    GpuImage _depthAttachment{};
};
