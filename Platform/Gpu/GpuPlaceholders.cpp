#include "GpuPlaceholders.h"

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <cstddef>
#include <utility>

namespace {

// As large as any block of a shader: a shader that finds the placeholder reads zeros, not what is beyond it.
constexpr std::size_t BufferBytes{4096};

constexpr GpuBufferUsage BufferUsage{GpuBufferUsage::Storage | GpuBufferUsage::Uniform | GpuBufferUsage::Vertex | GpuBufferUsage::Index};

VkImageSubresourceRange WholeOf(const GpuImageRef& image) {
    return {.aspectMask = VE::Vulkan::AspectOf(image.Format), .levelCount = 1, .layerCount = 1};
}

}

GpuPlaceholders::GpuPlaceholders(GpuDevice& device)
    : _buffer{VE::Vulkan::MakeBuffer(device.GetAllocator(), BufferBytes, VE::Vulkan::ToVulkan(BufferUsage), VE::Vulkan::MemoryAccess::Gpu)},
      _color{_makeTexel(device, GpuFormat::RGBA8, {})},
      _depth{_makeTexel(device, GpuFormat::Depth32, {.Compare = true})} {}

void GpuPlaceholders::Fill(const VkCommandBuffer commandBuffer, GpuImageLayouts& layouts) {
    _isFilled = true;
    vkCmdFillBuffer(commandBuffer, GetBuffer(), 0, VK_WHOLE_SIZE, 0);

    const GpuImageRef& color{_color.Ref.Image};
    constexpr VkClearColorValue white{.float32 = {1.f, 1.f, 1.f, 1.f}};
    const VkImageSubresourceRange colorRange{WholeOf(color)};
    layouts.Transition(commandBuffer, color, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdClearColorImage(commandBuffer, color.Handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &white, 1, &colorRange);
    layouts.Transition(commandBuffer, color, VE::Vulkan::ReadLayoutOf(color.Format));

    const GpuImageRef& depth{_depth.Ref.Image};
    constexpr VkClearDepthStencilValue farDepth{.depth = 1.f, .stencil = 0};
    const VkImageSubresourceRange depthRange{WholeOf(depth)};
    layouts.Transition(commandBuffer, depth, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdClearDepthStencilImage(commandBuffer, depth.Handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &farDepth, 1, &depthRange);
    layouts.Transition(commandBuffer, depth, VE::Vulkan::ReadLayoutOf(depth.Format));
}

#pragma region Getters

bool GpuPlaceholders::IsFilled() const {
    return _isFilled;
}

VkBuffer GpuPlaceholders::GetBuffer() const {
    return _buffer.Handle.get();
}

GpuTextureRef GpuPlaceholders::GetColor() const {
    return _color.Ref;
}

GpuTextureRef GpuPlaceholders::GetDepth() const {
    return _depth.Ref;
}

#pragma endregion

GpuPlaceholders::Texel GpuPlaceholders::_makeTexel(GpuDevice& device, const GpuFormat format, const GpuSamplerDesc& sampler) {
    const GpuImageUsage usage{VE::Formats::IsDepth(format) ? GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment : GpuImageUsage::Sampled};
    Texel texel{.Image = VE::Vulkan::MakeImage(device.GetAllocator(), {.Width = 1, .Height = 1, .Format = format, .Usage = usage})};
    texel.View = VE::Vulkan::MakeImageView(device.GetDevice(), texel.Image.get(), format, 1);
    texel.Ref = {.Image = {.Handle = texel.Image.get(), .View = texel.View.get(), .Format = format}, .Sampler = device.GetSampler(sampler).GetHandle()};
    return texel;
}
