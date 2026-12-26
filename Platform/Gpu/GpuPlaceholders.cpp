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
    return {.aspectMask = VE::Vulkan::AspectOf(image.Format), .levelCount = 1, .layerCount = image.Layers};
}

// It leaves the image as the shaders read it.
void ClearColor(const VkCommandBuffer commandBuffer, GpuImageLayouts& layouts, const GpuImageRef& image, const VkClearColorValue color) {
    const VkImageSubresourceRange range{WholeOf(image)};
    layouts.Transition(commandBuffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdClearColorImage(commandBuffer, image.Handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &range);
    layouts.Transition(commandBuffer, image, VE::Gpu::ReadLayoutOf(image));
}

}

GpuPlaceholders::GpuPlaceholders(GpuDevice& device)
    : _buffer{VE::Vulkan::MakeBuffer(device.GetAllocator(), BufferBytes, VE::Vulkan::ToVulkan(BufferUsage), VE::Vulkan::MemoryAccess::Gpu)},
      _color{device, {.Width = 1, .Height = 1}, {}},
      _cubeMap{device, {.Width = 1, .Height = 1, .IsCube = true}, {}},
      _depth{device, {.Width = 1, .Height = 1, .Format = GpuFormat::Depth32, .Usage = GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment}, {.Compare = true}},
      _storageImage{device, {.Width = 1, .Height = 1, .Format = GpuFormat::R32Float, .Usage = GpuImageUsage::Sampled | GpuImageUsage::Storage}, {}} {}

void GpuPlaceholders::Fill(const VkCommandBuffer commandBuffer, GpuImageLayouts& layouts) {
    _isFilled = true;
    vkCmdFillBuffer(commandBuffer, GetBuffer(), 0, VK_WHOLE_SIZE, 0);

    ClearColor(commandBuffer, layouts, _color.Ref.Image, {.float32 = {1.f, 1.f, 1.f, 1.f}});
    ClearColor(commandBuffer, layouts, _cubeMap.Ref.Image, {.float32 = {0.f, 0.f, 0.f, 0.f}});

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

GpuTextureRef GpuPlaceholders::GetCubeMap() const {
    return _cubeMap.Ref;
}

GpuTextureRef GpuPlaceholders::GetDepth() const {
    return _depth.Ref;
}

GpuStorageImageRef GpuPlaceholders::GetStorageImage() const {
    return {.Image = _storageImage.Ref.Image, .LevelView = _storageImage.Ref.Image.View};
}

#pragma endregion

GpuPlaceholders::Texel::Texel(GpuDevice& device, const GpuImageSpec& spec, const GpuSamplerDesc& sampler)
    : Image{VE::Vulkan::MakeImage(device.GetAllocator(), spec)},
      View{VE::Vulkan::MakeImageView(device.GetDevice(), Image.get(), spec, 1)},
      Ref{.Image = {.Handle = Image.get(), .View = View.get(), .Format = spec.Format, .Layers = VE::Vulkan::LayersOf(spec), .Usage = spec.Usage},
          .Sampler = device.GetSampler(sampler).GetHandle()} {}
