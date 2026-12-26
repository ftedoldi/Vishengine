#include "GpuShaderBindings.h"

#include "Platform/Gpu/VulkanTypes.h"

#include <vulkan/vulkan.h>

#include <cassert>
#include <utility>

namespace {

using VE::Bindings::BindingCount;
using VE::Bindings::FirstSamplerBinding;
using VE::Bindings::FirstStorageImageBinding;

constexpr uint32_t AllBindings{(1u << BindingCount) - 1};
static_assert(BindingCount < 32, "the bindings that are to be pushed are the bits of a uint32_t");

GpuTextureRef PlaceholderOf(const GpuPlaceholders& placeholders, const uint32_t binding) {
    switch (VE::Bindings::KindOf(binding)) {
        case GpuBindingKind::CubeSampler:
            return placeholders.GetCubeMap();
        case GpuBindingKind::DepthSampler:
            return placeholders.GetDepth();
        default:
            return placeholders.GetColor();
    }
}

VkDescriptorBufferInfo Describe(const GpuBoundBuffer& buffer) {
    return {.buffer = buffer.Storage, .offset = buffer.Offset, .range = buffer.Range};
}

VkDescriptorImageInfo Describe(const GpuTextureRef& texture) {
    return {.sampler = texture.Sampler, .imageView = texture.Image.View, .imageLayout = VE::Gpu::ReadLayoutOf(texture.Image)};
}

VkDescriptorImageInfo Describe(const GpuStorageImageRef& image) {
    return {.imageView = image.LevelView, .imageLayout = VE::Gpu::ReadLayoutOf(image.Image)};
}

}

GpuShaderBindings::GpuShaderBindings(const GpuPlaceholders& placeholders) : _placeholders{placeholders} {
    _buffers.fill({.Storage = placeholders.GetBuffer()});
    for (uint32_t binding{FirstSamplerBinding}; binding < FirstStorageImageBinding; ++binding) {
        _textures[binding - FirstSamplerBinding] = PlaceholderOf(placeholders, binding);
    }
    _storageImages.fill(placeholders.GetStorageImage());
    Invalidate();
}

#pragma region Binding

void GpuShaderBindings::BindBuffer(const uint32_t binding, const GpuBoundBuffer& buffer) {
    assert(binding < VE::Bindings::BufferCount);
    _buffers[binding] = buffer;
    _markDirty(binding);
}

void GpuShaderBindings::BindTexture(const uint32_t binding, const GpuTextureRef& texture) {
    assert(VE::Bindings::IsSampler(binding));
    _textures[binding - FirstSamplerBinding] = texture;
    _markDirty(binding);
}

void GpuShaderBindings::UnbindTexture(const uint32_t binding) {
    BindTexture(binding, PlaceholderOf(_placeholders, binding));
}

void GpuShaderBindings::BindStorageImage(const uint32_t binding, const GpuStorageImageRef& image) {
    assert(VE::Bindings::KindOf(binding) == GpuBindingKind::StorageImage && binding < BindingCount);
    _storageImages[binding - FirstStorageImageBinding] = image;
    _markDirty(binding);
}

void GpuShaderBindings::SetStorage(const uint64_t bufferId, const VkBuffer storage) {
    for (uint32_t binding{0}; binding < _buffers.size(); ++binding) {
        if (_buffers[binding].Id == bufferId) {
            _buffers[binding].Storage = storage;
            _markDirty(binding);
        }
    }
}

void GpuShaderBindings::Unbind(const VkImage image) {
    for (uint32_t binding{FirstSamplerBinding}; binding < FirstStorageImageBinding; ++binding) {
        if (_textures[binding - FirstSamplerBinding].Image.Handle == image) {
            UnbindTexture(binding);
        }
    }
    for (uint32_t binding{FirstStorageImageBinding}; binding < BindingCount; ++binding) {
        if (_storageImages[binding - FirstStorageImageBinding].Image.Handle == image) {
            BindStorageImage(binding, _placeholders.GetStorageImage());
        }
    }
}

#pragma endregion

#pragma region Recording

void GpuShaderBindings::Invalidate() {
    _dirty.fill(AllBindings);
}

void GpuShaderBindings::Push(const VkCommandBuffer commandBuffer, const GpuBindingLayout& layout, const GpuPipelineKind kind) {
    const uint32_t dirty{std::exchange(_dirty[std::to_underlying(kind)], 0)};
    if (dirty == 0) {
        return;
    }
    std::array<VkDescriptorBufferInfo, VE::Bindings::BufferCount> buffers{};
    std::array<VkDescriptorImageInfo, BindingCount - FirstSamplerBinding> images{};
    std::array<VkWriteDescriptorSet, BindingCount> writes{};
    std::size_t count{0};
    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        if ((dirty & (1u << binding)) == 0) {
            continue;
        }
        VkWriteDescriptorSet& write{writes[count++]};
        write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                 .dstBinding = binding,
                 .descriptorCount = 1,
                 .descriptorType = VE::Vulkan::DescriptorTypeOf(binding)};
        if (binding < FirstSamplerBinding) {
            buffers[binding] = Describe(_buffers[binding]);
            write.pBufferInfo = &buffers[binding];
        } else {
            const uint32_t image{binding - FirstSamplerBinding};
            images[image] = VE::Bindings::IsSampler(binding) ? Describe(_textures[image]) : Describe(_storageImages[binding - FirstStorageImageBinding]);
            write.pImageInfo = &images[image];
        }
    }
    layout.Push(commandBuffer, kind, std::span{writes}.first(count));
}

#pragma endregion

std::span<const GpuTextureRef> GpuShaderBindings::GetTextures() const {
    return _textures;
}

std::span<const GpuStorageImageRef> GpuShaderBindings::GetStorageImages() const {
    return _storageImages;
}

void GpuShaderBindings::_markDirty(const uint32_t binding) {
    for (uint32_t& dirty : _dirty) {
        dirty |= 1u << binding;
    }
}
