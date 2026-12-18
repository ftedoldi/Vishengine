#include "Framebuffer.h"

#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Platform/RenderFormats.h"

#include <array>
#include <cassert>
#include <utility>

namespace {

// The formats that every GPU draws on, for what OpenGL had as RGB8 and 24 bits of depth.
VkFormat ToVulkan(const AttachmentFormat format) {
    switch (format) {
        case AttachmentFormat::RGB8:
        case AttachmentFormat::RGBA8:
            return VE::RenderFormats::Color;
        case AttachmentFormat::Depth24Stencil8:
        case AttachmentFormat::Depth32F:
            return VE::RenderFormats::Depth;
    }
    std::unreachable();
}

bool IsDepthFormat(const AttachmentFormat format) {
    return format == AttachmentFormat::Depth24Stencil8 || format == AttachmentFormat::Depth32F;
}

VkFilter ToVulkan(const TextureFilter filter) {
    return filter == TextureFilter::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
}

VkSamplerAddressMode ToVulkan(const TextureWrap wrap) {
    switch (wrap) {
        case TextureWrap::Repeat:        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case TextureWrap::ClampToEdge:   return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case TextureWrap::ClampToBorder: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    }
    std::unreachable();
}

GpuImage MakeAttachment(GpuDevice& device, const AttachmentSpec& spec, const int32_t width, const int32_t height) {
    const bool isDepth{IsDepthFormat(spec.Format)};
    return GpuImage{device,
                    {.Width = static_cast<uint32_t>(width),
                     .Height = static_cast<uint32_t>(height),
                     .Format = ToVulkan(spec.Format),
                     .MipLevels = 1,
                     .Usage = GpuImageUsage::Sampled | (isDepth ? GpuImageUsage::DepthAttachment : GpuImageUsage::ColorAttachment)}};
}

VkSampler MakeSampler(GpuDevice& device, const AttachmentSpec& spec) {
    // The border of a depth image is the far plane, as it was for the shadow map.
    return device.GetSampler({.MinFilter = ToVulkan(spec.MinFilter),
                              .MagFilter = ToVulkan(spec.MagFilter),
                              .WrapU = ToVulkan(spec.WrapS),
                              .WrapV = ToVulkan(spec.WrapT),
                              .Border = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE});
}

}

Framebuffer::Framebuffer(GpuDevice& device, FramebufferSpec spec) : _device{device}, _spec{std::move(spec)} {
    _createAttachments();
}

#pragma region Binding

void Framebuffer::Bind() const {
    BindWithoutClearing();

    GpuClear clear{};
    if (!_spec.ColorAttachments.empty()) {
        clear.Color = VkClearColorValue{.float32 = {_spec.ClearColor.r, _spec.ClearColor.g, _spec.ClearColor.b, _spec.ClearColor.a}};
    }
    if (_spec.DepthAttachment.has_value()) {
        clear.Depth = 1.f;
    }
    if (clear.Color || clear.Depth) {
        _device.GetCommands().ClearRenderTarget(clear);
    }
}

void Framebuffer::BindWithoutClearing() const {
    auto& commands{_device.GetCommands()};
    std::array<const GpuImage*, 4> colors{};
    assert(_colorAttachments.size() <= colors.size());
    for (auto index{0uz}; index < _colorAttachments.size(); ++index) {
        colors[index] = &_colorAttachments[index];
    }
    commands.SetRenderTarget(std::span{colors}.first(_colorAttachments.size()), _spec.DepthAttachment ? &_depthAttachment : nullptr);
    commands.SetViewport(_spec.ViewportX, _spec.ViewportY, static_cast<uint32_t>(_spec.Width), static_cast<uint32_t>(_spec.Height));
}

#pragma endregion

#pragma region Getters

const GpuImage& Framebuffer::GetColorImage(const std::size_t index) const {
    assert(index < _colorAttachments.size());
    return _colorAttachments[index];
}

const GpuImage& Framebuffer::GetDepthImage() const {
    assert(_spec.DepthAttachment.has_value());
    return _depthAttachment;
}

bool Framebuffer::HasDepth() const {
    return _spec.DepthAttachment.has_value();
}

VkSampler Framebuffer::GetColorSampler(const std::size_t index) const {
    assert(index < _spec.ColorAttachments.size());
    return MakeSampler(_device, _spec.ColorAttachments[index]);
}

VkSampler Framebuffer::GetDepthSampler() const {
    assert(_spec.DepthAttachment.has_value());
    return MakeSampler(_device, *_spec.DepthAttachment);
}

#pragma endregion

void Framebuffer::Resize(const int32_t width, const int32_t height) {
    if (!_spec.ResizableWithViewport) return;
    if (width <= 0 || height <= 0) return;
    if (width == _spec.Width && height == _spec.Height) return;

    _spec.Width = width;
    _spec.Height = height;

    _colorAttachments.clear();
    _depthAttachment = GpuImage{};
    _createAttachments();
}

void Framebuffer::PresentToWindow(const GpuImage& windowImage) const {
    _device.GetCommands().Blit(_colorAttachments.front(), windowImage);
}

void Framebuffer::_createAttachments() {
    _colorAttachments.reserve(_spec.ColorAttachments.size());
    for (const auto& colorSpec : _spec.ColorAttachments) {
        assert(!IsDepthFormat(colorSpec.Format));
        _colorAttachments.push_back(MakeAttachment(_device, colorSpec, _spec.Width, _spec.Height));
    }
    if (_spec.DepthAttachment.has_value()) {
        assert(IsDepthFormat(_spec.DepthAttachment->Format));
        _depthAttachment = MakeAttachment(_device, *_spec.DepthAttachment, _spec.Width, _spec.Height);
    }
}
