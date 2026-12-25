#include "GpuPlaceholders.h"

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/VulkanTypes.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"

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
      _color{device, GpuFormat::RGBA8, GpuImageUsage::Sampled, {}},
      _depth{device, GpuFormat::Depth32, GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment, {.Compare = true}},
      _storageImage{device, GpuFormat::R32Float, GpuImageUsage::Sampled | GpuImageUsage::Storage, {}} {}

void GpuPlaceholders::Fill(const VkCommandBuffer commandBuffer, GpuImageLayouts& layouts) {
    _isFilled = true;
    vkCmdFillBuffer(commandBuffer, GetBuffer(), 0, VK_WHOLE_SIZE, 0);

    const GpuImageRef& color{_color.Ref.Image};
    constexpr VkClearColorValue white{.float32 = {1.f, 1.f, 1.f, 1.f}};
    const VkImageSubresourceRange colorRange{WholeOf(color)};
    layouts.Transition(commandBuffer, color, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdClearColorImage(commandBuffer, color.Handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &white, 1, &colorRange);
    layouts.Transition(commandBuffer, color, VE::Gpu::ReadLayoutOf(color));

    const GpuImageRef& depth{_depth.Ref.Image};
    constexpr VkClearDepthStencilValue farDepth{.depth = VE::DepthRange::FarthestDepth, .stencil = 0};
    const VkImageSubresourceRange depthRange{WholeOf(depth)};
    layouts.Transition(commandBuffer, depth, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdClearDepthStencilImage(commandBuffer, depth.Handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &farDepth, 1, &depthRange);
    layouts.Transition(commandBuffer, depth, VE::Gpu::ReadLayoutOf(depth));

    layouts.Transition(commandBuffer, _storageImage.Ref.Image, VE::Gpu::ReadLayoutOf(_storageImage.Ref.Image));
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

GpuStorageImageRef GpuPlaceholders::GetStorageImage() const {
    return {.Image = _storageImage.Ref.Image, .LevelView = _storageImage.Ref.Image.View};
}

#pragma endregion

GpuPlaceholders::Texel::Texel(GpuDevice& device, const GpuFormat format, const GpuImageUsage usage, const GpuSamplerDesc& sampler)
    : Image{VE::Vulkan::MakeImage(device.GetAllocator(), {.Width = 1, .Height = 1, .Format = format, .Usage = usage})},
      View{VE::Vulkan::MakeImageView(device.GetDevice(), Image.get(), format, 1)},
      Ref{GpuTextureRef{.Image = {.Handle = Image.get(), .View = View.get(), .Format = format, .Usage = usage}, .Sampler = device.GetSampler(sampler).GetHandle()}} {}
