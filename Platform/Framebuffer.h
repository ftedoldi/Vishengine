#pragma once

#include "glm/vec2.hpp"
#include "glm/vec4.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

enum class AttachmentFormat : uint8_t {
    RGB8,
    RGBA8,
    Depth24Stencil8,
    Depth32F,
};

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

class Framebuffer {
public:
    explicit Framebuffer(FramebufferSpec spec);

    ~Framebuffer();

    Framebuffer(const Framebuffer&) = delete;

    Framebuffer& operator=(const Framebuffer&) = delete;

    Framebuffer(Framebuffer&&) = delete;

    Framebuffer& operator=(Framebuffer&&) = delete;

#pragma region Binding

    // Binds it for drawing, and clears it.
    void Bind() const;

    void BindWithoutClearing() const;

#pragma endregion

#pragma region Getters

    [[nodiscard]] uint32_t GetColorAttachmentID(size_t index = 0) const;

    [[nodiscard]] uint32_t GetDepthAttachmentID() const;

    /** @return Width and height of the attachments, in pixels. */
    [[nodiscard]] glm::ivec2 GetSize() const;

#pragma endregion

    void Resize(int32_t width, int32_t height);

    // Copies the first color attachment to the whole window, which has the given size in pixels.
    void PresentToWindow(int32_t windowWidth, int32_t windowHeight) const;

private:
    void _createAttachments();

    void _destroyAttachments();

    FramebufferSpec _spec{};

    uint32_t _framebuffer{};

    std::vector<uint32_t> _colorAttachments{};

    uint32_t _depthAttachment{};
};