#include "GpuRenderTarget.h"

#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cassert>
#include <utility>

namespace {

// A color as an image is cleared to it: floats, or the integers that an image of integers holds.
VkClearColorValue ClearColorOf(const glm::vec4 color, const GpuFormat format) {
    if (VE::Formats::IsUnsignedInteger(format)) {
        return {.uint32 = {static_cast<uint32_t>(color.r), static_cast<uint32_t>(color.g), static_cast<uint32_t>(color.b), static_cast<uint32_t>(color.a)}};
    }
    return {.float32 = {color.r, color.g, color.b, color.a}};
}

// An image of a scope, cleared when it is given a value and kept as it is when it is not.
VkRenderingAttachmentInfo Attach(const VkImageView view, const VkImageLayout layout, const std::optional<VkClearValue>& clear) {
    return {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = view,
        .imageLayout = layout,
        .loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = clear.value_or(VkClearValue{}),
    };
}

}

#pragma region Images

void GpuRenderTarget::Set(const std::span<const GpuImage* const> colors, const GpuImage* const depth) {
    assert(!_isOpen && colors.size() <= _colors.size());
    std::ranges::transform(colors, _colors.begin(), [](const GpuImage* const color) { return _describe(*color); });
    _colorCount = colors.size();
    _depth = depth != nullptr ? std::optional{_describe(*depth)} : std::nullopt;
}

void GpuRenderTarget::Reset() {
    assert(!_isOpen);
    _colorCount = 0;
    _depth.reset();
    _pendingClear.reset();
}

bool GpuRenderTarget::Has(const VkImage image) const {
    return std::ranges::any_of(_getColors(), [image](const Image& color) { return color.Ref.Handle == image; }) || (_depth && _depth->Ref.Handle == image);
}

bool GpuRenderTarget::IsEmpty() const {
    return _colorCount == 0 && !_depth;
}

VkExtent2D GpuRenderTarget::GetSize() const {
    assert(!IsEmpty());
    return _colorCount > 0 ? _colors.front().Size : _depth->Size;
}

#pragma endregion

#pragma region Scope

void GpuRenderTarget::Clear(const GpuClear& clear) {
    assert(!_isOpen && !IsEmpty());
    GpuClear& pending{_pendingClear ? *_pendingClear : _pendingClear.emplace()};
    pending.Color = clear.Color ? clear.Color : pending.Color;
    pending.Depth = clear.Depth ? clear.Depth : pending.Depth;
}

void GpuRenderTarget::Begin(const VkCommandBuffer commandBuffer, GpuImageLayouts& layouts) {
    if (_isOpen) {
        return;
    }
    assert(!IsEmpty());
    const GpuClear clear{std::exchange(_pendingClear, std::nullopt).value_or(GpuClear{})};
    std::array<VkRenderingAttachmentInfo, VE::Gpu::MaxColorImages> colorInfos{};
    std::ranges::transform(_getColors(), colorInfos.begin(), [&](const Image& color) {
        layouts.Transition(commandBuffer, color.Ref, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        const auto value{clear.Color.transform([&color](const glm::vec4 wanted) { return VkClearValue{.color = ClearColorOf(wanted, color.Ref.Format)}; })};
        return Attach(color.Ref.View, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, value);
    });
    VkRenderingAttachmentInfo depthInfo{};
    if (_depth) {
        layouts.Transition(commandBuffer, _depth->Ref, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        const auto value{clear.Depth.transform([](const float wanted) { return VkClearValue{.depthStencil = {.depth = wanted}}; })};
        depthInfo = Attach(_depth->Ref.View, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, value);
    }
    const VkRenderingInfo info{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {.offset = {0, 0}, .extent = GetSize()},
        .layerCount = 1,
        .colorAttachmentCount = static_cast<uint32_t>(_colorCount),
        .pColorAttachments = colorInfos.data(),
        .pDepthAttachment = _depth ? &depthInfo : nullptr,
    };
    vkCmdBeginRendering(commandBuffer, &info);
    _isOpen = true;
    ++_scopeCount;
}

void GpuRenderTarget::End(const VkCommandBuffer commandBuffer, GpuImageLayouts& layouts) {
    if (!_isOpen) {
        return;
    }
    vkCmdEndRendering(commandBuffer);
    _isOpen = false;
    const auto leaveReadable{[&](const Image& image) {
        if (image.IsSampled) {
            layouts.Transition(commandBuffer, image.Ref, VE::Vulkan::ReadLayoutOf(image.Ref.Format));
        }
    }};
    std::ranges::for_each(_getColors(), leaveReadable);
    if (_depth) {
        leaveReadable(*_depth);
    }
}

bool GpuRenderTarget::IsOpen() const {
    return _isOpen;
}

bool GpuRenderTarget::HasPendingClear() const {
    return _pendingClear.has_value();
}

uint64_t GpuRenderTarget::GetScopeCount() const {
    return _scopeCount;
}

#pragma endregion

GpuRenderTarget::Image GpuRenderTarget::_describe(const GpuImage& image) {
    return {.Ref = VE::Gpu::RefTo(image), .Size = {image.GetWidth(), image.GetHeight()}, .IsSampled = image.IsSampled()};
}

std::span<const GpuRenderTarget::Image> GpuRenderTarget::_getColors() const {
    return std::span{_colors}.first(_colorCount);
}
