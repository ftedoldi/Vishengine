#pragma once

#include "Platform/GpuImage.h"

#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

class GpuDevice;

enum class AttachmentFormat : uint8_t {
    RGB8,
    RGBA8,
    Depth24Stencil8,
    Depth32F,
};

// What an attachment is stored as. Every one is an image that can be sampled: the value is kept for what asks for a renderbuffer.
enum class AttachmentStorage : uint8_t {
    Texture,
    Renderbuffer,
};

enum class TextureFilter : uint8_t {
    Nearest,
    Linear,
};

enum class TextureWrap : uint8_t {
    Repeat,
    ClampToEdge,
    ClampToBorder,
};

struct AttachmentSpec {
    AttachmentFormat Format{AttachmentFormat::RGBA8};
    AttachmentStorage Storage{AttachmentStorage::Texture};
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

// The images that a view is drawn on. The 3 channels of RGB8 are stored in 4, and the 24 bits of the depth in 32 floats: the GPUs do not
// all draw on the others. The scene is drawn with y up, as OpenGL did, and the images are stored from their top row.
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
    [[nodiscard]] VkSampler GetColorSampler(std::size_t index = 0) const;

    [[nodiscard]] VkSampler GetDepthSampler() const;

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
