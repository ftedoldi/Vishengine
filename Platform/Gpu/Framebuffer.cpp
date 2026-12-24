#include "Framebuffer.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuRenderTarget.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <span>
#include <utility>

namespace {

GpuImage MakeImage(GpuDevice& device, const GpuFormat format, const FramebufferSpec& spec) {
    const GpuImageUsage drawnOn{VE::Formats::IsDepth(format) ? GpuImageUsage::DepthAttachment : GpuImageUsage::ColorAttachment};
    return GpuImage{device, {.Width = static_cast<uint32_t>(spec.Width), .Height = static_cast<uint32_t>(spec.Height), .Format = format, .Usage = GpuImageUsage::Sampled | drawnOn}};
}

}

Framebuffer::Framebuffer(GpuDevice& device, FramebufferSpec spec) : _device{device}, _spec{std::move(spec)} {
    assert(_spec.ColorFormats.size() <= VE::Gpu::MaxColorImages && std::ranges::none_of(_spec.ColorFormats, VE::Formats::IsDepth));
    assert(!_spec.DepthFormat || VE::Formats::IsDepth(*_spec.DepthFormat));
    _makeImages();
}

#pragma region Binding

void Framebuffer::Bind() const {
    BindWithoutClearing();
    GpuClear clear{};
    if (!_spec.ColorFormats.empty()) {
        clear.Color = _spec.ClearColor;
    }
    if (_spec.DepthFormat) {
        clear.Depth = 1.f;
    }
    _device.GetCommands().ClearRenderTarget(clear);
}

void Framebuffer::BindWithoutClearing() const {
    std::array<const GpuImage*, VE::Gpu::MaxColorImages> colors{};
    std::ranges::transform(_colorImages, colors.begin(), [](const GpuImage& image) { return &image; });
    _device.GetCommands().SetRenderTarget(std::span{colors}.first(_colorImages.size()), _spec.DepthFormat ? &_depthImage : nullptr);
}

void Framebuffer::BindImage(const std::size_t index) const {
    const std::array colors{&GetColorImage(index)};
    _device.GetCommands().SetRenderTarget(colors, _spec.DepthFormat ? &_depthImage : nullptr);
}

#pragma endregion

#pragma region Getters

std::size_t Framebuffer::GetColorImageCount() const {
    return _colorImages.size();
}

const GpuImage& Framebuffer::GetColorImage(const std::size_t index) const {
    assert(index < _colorImages.size());
    return _colorImages[index];
}

const GpuImage& Framebuffer::GetDepthImage() const {
    assert(_spec.DepthFormat);
    return _depthImage;
}

glm::ivec2 Framebuffer::GetSize() const {
    return {_spec.Width, _spec.Height};
}

#pragma endregion

void Framebuffer::Resize(const int32_t width, const int32_t height) {
    const bool isSameSize{width == _spec.Width && height == _spec.Height};
    if (!_spec.ResizableWithViewport || width <= 0 || height <= 0 || isSameSize) {
        return;
    }
    _spec.Width = width;
    _spec.Height = height;
    _makeImages();
}

void Framebuffer::PresentToWindow(const GpuImage& windowImage) const {
    _device.GetCommands().Blit(_colorImages.front(), windowImage);
}

void Framebuffer::_makeImages() {
    _colorImages.clear();
    for (const GpuFormat format : _spec.ColorFormats) {
        _colorImages.push_back(MakeImage(_device, format, _spec));
    }
    if (_spec.DepthFormat) {
        _depthImage = MakeImage(_device, *_spec.DepthFormat, _spec);
    }
}
