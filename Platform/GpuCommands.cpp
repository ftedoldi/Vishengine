#include "GpuCommands.h"

#include "Platform/GpuBuffer.h"
#include "Platform/GpuConstants.h"
#include "Platform/GpuDevice.h"
#include "Platform/GpuImage.h"
#include "Platform/GpuPipeline.h"
#include "Platform/VulkanCheck.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstring>

namespace {

using VE::Vulkan::Check;

// What vkCmdUpdateBuffer takes inside the command buffer: more goes through the staging memory.
constexpr std::size_t MaxInlineUpdateBytes{8192};

constexpr std::size_t StagingChunkBytes{16u << 20};

// A buffer is bound for the dummy, for what has nothing bound: it must be as large as any block of a shader.
constexpr std::size_t DummyBytes{4096};

constexpr VkShaderStageFlags AllShaderStages{VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT};

// Where a barrier of the buffers goes: everything that reads or writes a buffer. What is written by a copy or a shader is read by all.
constexpr VkPipelineStageFlags2 BufferStages{VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT |
                                              VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                                              VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT};

constexpr VkAccessFlags2 BufferReads{VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_UNIFORM_READ_BIT | VK_ACCESS_2_TRANSFER_READ_BIT |
                                      VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT};

constexpr VkAccessFlags2 BufferWrites{VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT};

// What a layout of an image is for: the stages that use the image in it, and what they do. A read-only layout has no writes.
struct LayoutScope {
    VkPipelineStageFlags2 Stages{};
    VkAccessFlags2 Writes{};
    VkAccessFlags2 Reads{};
};

constexpr VkPipelineStageFlags2 DepthTestStages{VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT};

constexpr VkPipelineStageFlags2 ShaderStages{VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT};

LayoutScope ScopeOf(const VkImageLayout layout) {
    switch (layout) {
        case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
            return {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT};
        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
            return {DepthTestStages, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT};
        case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
            return {ShaderStages, 0, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
            return {DepthTestStages | ShaderStages, 0, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
        case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
            return {VK_PIPELINE_STAGE_2_TRANSFER_BIT, 0, VK_ACCESS_2_TRANSFER_READ_BIT};
        case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
            return {VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, 0};
        case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
            // What presenting waits for is everything that was written.
            return {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, 0};
        case VK_IMAGE_LAYOUT_UNDEFINED:
            // Nothing is kept: what it follows is the acquire of an image of the window, which the submission waits for before these stages.
            return {VE::Gpu::ImageFirstUseStages, 0, 0};
        default:
            return {};
    }
}

VkImageLayout ReadLayoutOf(const bool isDepth) {
    return isDepth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

VkDescriptorType TypeOfBinding(const uint32_t binding) {
    if (binding >= VE::Bindings::TextureDiffuseBinding) {
        return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    }
    return binding >= VE::Bindings::StepBinding ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
}

// The index of a bind point in the arrays that have one value for graphics and one for compute.
std::size_t BindPointIndex(const VkPipelineBindPoint bindPoint) {
    return bindPoint == VK_PIPELINE_BIND_POINT_COMPUTE ? 1 : 0;
}

std::size_t AlignUp(const std::size_t value, const std::size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

// A barrier between two layouts of the levels of an image.
void RecordImageBarrier(const VkCommandBuffer commandBuffer, const VkImage image, const VkImageAspectFlags aspect, const uint32_t firstLevel,
                        const uint32_t levels, const VkImageLayout from, const VkImageLayout to) {
    const LayoutScope source{ScopeOf(from)};
    const LayoutScope destination{ScopeOf(to)};
    const VkImageMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = source.Stages,
        .srcAccessMask = source.Writes,
        .dstStageMask = destination.Stages,
        .dstAccessMask = destination.Writes | destination.Reads,
        .oldLayout = from,
        .newLayout = to,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {.aspectMask = aspect, .baseMipLevel = firstLevel, .levelCount = levels, .layerCount = 1},
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

uint32_t LevelSize(const uint32_t size, const uint32_t level) {
    return std::max(1u, size >> level);
}

}

GpuCommands::GpuCommands(GpuDevice& device) : _device{device} {
    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = DummyBytes,
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                 VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    const VmaAllocationCreateInfo allocationInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &_dummyBuffer, &_dummyAllocation, nullptr), "vmaCreateBuffer");

    // A 1 x 1 white image, and a 1 x 1 far depth.
    const auto makeImage{[this](const VkFormat format, const VkImageUsageFlags usage, VkImage& image, VkImageView& view, VmaAllocation_T*& allocation) {
        const VkImageCreateInfo imageInfo{
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = VK_IMAGE_TYPE_2D,
            .format = format,
            .extent = {1, 1, 1},
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = usage | VK_IMAGE_USAGE_SAMPLED_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        };
        const VmaAllocationCreateInfo imageAllocation{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
        VmaAllocation made{};
        Check(vmaCreateImage(_device.GetAllocator(), &imageInfo, &imageAllocation, &image, &made, nullptr), "vmaCreateImage");
        allocation = made;
        const VkImageViewCreateInfo viewInfo{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = format,
            .subresourceRange = {.aspectMask = (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0 ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT,
                                 .levelCount = 1,
                                 .layerCount = 1},
        };
        Check(vkCreateImageView(_device.GetDevice(), &viewInfo, nullptr, &view), "vkCreateImageView");
    }};
    makeImage(VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_TRANSFER_DST_BIT, _dummyColor, _dummyColorView, _dummyColorAllocation);
    makeImage(VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, _dummyDepth, _dummyDepthView, _dummyDepthAllocation);
    _dummyColorSampler = _device.GetSampler({});
    _dummyDepthSampler = _device.GetSampler({.Compare = true});

    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        _bindings[binding].Buffer = _dummyBuffer;
    }
    for (uint32_t binding{VE::Bindings::TextureDiffuseBinding}; binding < BindingCount; ++binding) {
        const bool isShadowMap{binding == VE::Bindings::ShadowMapBinding};
        _bindings[binding] = {.Image = isShadowMap ? _dummyDepth : _dummyColor,
                              .View = isShadowMap ? _dummyDepthView : _dummyColorView,
                              .Sampler = isShadowMap ? _dummyDepthSampler : _dummyColorSampler,
                              .Aspect = isShadowMap ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT,
                              .Layout = ReadLayoutOf(isShadowMap)};
    }
}

GpuCommands::~GpuCommands() {
    // The device waited for the GPU.
    const VkDevice device{_device.GetDevice()};
    for (const auto& chunk : _chunks) {
        vmaDestroyBuffer(_device.GetAllocator(), chunk.Buffer, chunk.Allocation);
    }
    if (_readbackBuffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(_device.GetAllocator(), _readbackBuffer, _readbackAllocation);
    }
    vkDestroyImageView(device, _dummyColorView, nullptr);
    vmaDestroyImage(_device.GetAllocator(), _dummyColor, _dummyColorAllocation);
    vkDestroyImageView(device, _dummyDepthView, nullptr);
    vmaDestroyImage(_device.GetAllocator(), _dummyDepth, _dummyDepthAllocation);
    vmaDestroyBuffer(_device.GetAllocator(), _dummyBuffer, _dummyAllocation);
}

#pragma region Buffers

void GpuCommands::Update(const GpuBuffer& buffer, const std::size_t offset, const std::span<const std::byte> bytes) {
    assert(buffer.HasStorage() && offset + bytes.size() <= buffer.GetBytes());
    if (bytes.empty()) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    // Copies are not made inside the scope of a render target.
    _endRendering();
    _beforeAccess(true);
    if (bytes.size() <= MaxInlineUpdateBytes && offset % 4 == 0 && bytes.size() % 4 == 0) {
        vkCmdUpdateBuffer(commandBuffer, buffer.GetHandle(), offset, bytes.size(), bytes.data());
    } else {
        const StagingSpace staging{_allocateStaging(bytes.size())};
        std::memcpy(staging.Mapped, bytes.data(), bytes.size());
        const VkBufferCopy region{.srcOffset = staging.Offset, .dstOffset = offset, .size = bytes.size()};
        vkCmdCopyBuffer(commandBuffer, staging.Buffer, buffer.GetHandle(), 1, &region);
    }
    _hasPendingWrites = true;
}

void GpuCommands::Copy(const GpuBuffer& source, const std::size_t sourceOffset, const GpuBuffer& destination, const std::size_t destinationOffset,
                       const std::size_t bytes) {
    assert(source.HasStorage() && destination.HasStorage());
    assert(sourceOffset + bytes <= source.GetBytes() && destinationOffset + bytes <= destination.GetBytes());
    if (bytes == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    _beforeAccess(true);
    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = destinationOffset, .size = bytes};
    vkCmdCopyBuffer(commandBuffer, source.GetHandle(), destination.GetHandle(), 1, &region);
    _hasPendingWrites = true;
    // The source was read: a write to it waits for the copy.
    _hasPendingReads = true;
}

void GpuCommands::Clear(const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes, const std::span<const uint32_t> pattern) {
    assert(buffer.HasStorage() && offset + bytes <= buffer.GetBytes() && !pattern.empty());
    assert(offset % 4 == 0 && bytes % (pattern.size() * 4) == 0);
    if (bytes == 0) {
        return;
    }
    if (pattern.size() > 1) {
        // vkCmdFillBuffer repeats one word: a pattern of more is sent.
        std::vector<uint32_t> words(bytes / 4);
        for (auto word{0uz}; word < words.size(); ++word) {
            words[word] = pattern[word % pattern.size()];
        }
        Update(buffer, offset, std::as_bytes(std::span{words}));
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    _beforeAccess(true);
    vkCmdFillBuffer(commandBuffer, buffer.GetHandle(), offset, bytes, pattern.front());
    _hasPendingWrites = true;
}

void GpuCommands::Read(const GpuBuffer& buffer, const std::size_t offset, const std::span<std::byte> bytes) {
    assert(buffer.HasStorage() && offset + bytes.size() <= buffer.GetBytes());
    if (bytes.empty()) {
        return;
    }
    _ensureReadback(bytes.size());
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    _beforeAccess(false);
    const VkBufferCopy region{.srcOffset = offset, .dstOffset = 0, .size = bytes.size()};
    vkCmdCopyBuffer(commandBuffer, buffer.GetHandle(), _readbackBuffer, 1, &region);
    _finishRead(bytes);
}

void GpuCommands::CopyToHost(const GpuBuffer& source, const std::size_t sourceOffset, const VkBuffer hostBuffer, const std::size_t bytes) {
    assert(source.HasStorage() && sourceOffset + bytes <= source.GetBytes() && bytes > 0);
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    _beforeAccess(false);
    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = 0, .size = bytes};
    vkCmdCopyBuffer(commandBuffer, source.GetHandle(), hostBuffer, 1, &region);
    // What the copy wrote is there for the CPU when the GPU is done.
    const VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
    // The source was read: a write to it waits for the copy.
    _hasPendingReads = true;
}

#pragma endregion

#pragma region Images

void GpuCommands::Update(const GpuImage& image, const uint32_t level, const std::span<const std::byte> texels) {
    assert(!image.IsEmpty() && level < image.GetMipLevels());
    if (texels.empty()) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    _transition(image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const StagingSpace staging{_allocateStaging(texels.size())};
    std::memcpy(staging.Mapped, texels.data(), texels.size());
    const VkBufferImageCopy region{
        .bufferOffset = staging.Offset,
        .imageSubresource = {.aspectMask = image.GetAspect(), .mipLevel = level, .layerCount = 1},
        .imageExtent = {LevelSize(image.GetWidth(), level), LevelSize(image.GetHeight(), level), 1},
    };
    vkCmdCopyBufferToImage(commandBuffer, staging.Buffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void GpuCommands::GenerateMipmaps(const GpuImage& image) {
    assert(!image.IsEmpty() && image.GetMipLevels() > 0);
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    // Each level is made from the one before: the one before is read, so it becomes a source, and the level it makes is written.
    _transition(image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const uint32_t levels{image.GetMipLevels()};
    for (uint32_t level{1}; level < levels; ++level) {
        RecordImageBarrier(commandBuffer, image.GetHandle(), image.GetAspect(), level - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        const VkImageBlit region{
            .srcSubresource = {.aspectMask = image.GetAspect(), .mipLevel = level - 1, .layerCount = 1},
            .srcOffsets = {{0, 0, 0}, {static_cast<int32_t>(LevelSize(image.GetWidth(), level - 1)), static_cast<int32_t>(LevelSize(image.GetHeight(), level - 1)), 1}},
            .dstSubresource = {.aspectMask = image.GetAspect(), .mipLevel = level, .layerCount = 1},
            .dstOffsets = {{0, 0, 0}, {static_cast<int32_t>(LevelSize(image.GetWidth(), level)), static_cast<int32_t>(LevelSize(image.GetHeight(), level)), 1}},
        };
        vkCmdBlitImage(commandBuffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_LINEAR);
    }
    // The levels that were read are sources, and the last one is not: all of them are made readable by the shaders.
    if (levels > 1) {
        RecordImageBarrier(commandBuffer, image.GetHandle(), image.GetAspect(), 0, levels - 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    RecordImageBarrier(commandBuffer, image.GetHandle(), image.GetAspect(), levels - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    _layouts[image.GetHandle()] = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

void GpuCommands::Blit(const GpuImage& source, const GpuImage& destination) {
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    _transition(source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    _transition(destination, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkImageBlit region{
        .srcSubresource = {.aspectMask = source.GetAspect(), .layerCount = 1},
        .srcOffsets = {{0, 0, 0}, {static_cast<int32_t>(source.GetWidth()), static_cast<int32_t>(source.GetHeight()), 1}},
        .dstSubresource = {.aspectMask = destination.GetAspect(), .layerCount = 1},
        .dstOffsets = {{0, 0, 0}, {static_cast<int32_t>(destination.GetWidth()), static_cast<int32_t>(destination.GetHeight()), 1}},
    };
    vkCmdBlitImage(commandBuffer, source.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region,
                   VK_FILTER_LINEAR);
}

void GpuCommands::ReadImage(const GpuImage& image, const uint32_t x, const uint32_t y, const uint32_t width, const uint32_t height,
                            const std::span<std::byte> texels) {
    assert(!image.IsEmpty() && x + width <= image.GetWidth() && y + height <= image.GetHeight() && texels.size() > 0);
    _ensureReadback(texels.size());
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _endRendering();
    _transition(image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    const VkBufferImageCopy region{
        .bufferOffset = 0,
        .imageSubresource = {.aspectMask = image.GetAspect(), .mipLevel = 0, .layerCount = 1},
        .imageOffset = {static_cast<int32_t>(x), static_cast<int32_t>(y), 0},
        .imageExtent = {width, height, 1},
    };
    vkCmdCopyImageToBuffer(commandBuffer, image.GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, _readbackBuffer, 1, &region);
    _finishRead(texels);
}

void GpuCommands::Transition(const GpuImage& image, const VkImageLayout layout) {
    static_cast<void>(GetCommandBuffer());
    _endRendering();
    _transition(image, layout);
}

#pragma endregion

#pragma region Resources of the shaders

void GpuCommands::BindStorageBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(binding < VE::Bindings::StepBinding);
    _bindBuffer(binding, buffer, offset, bytes);
}

void GpuCommands::BindUniformBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(binding >= VE::Bindings::StepBinding && binding < VE::Bindings::TextureDiffuseBinding);
    _bindBuffer(binding, buffer, offset, bytes);
}

void GpuCommands::BindTexture(const uint32_t binding, const GpuImage& image, const VkSampler sampler) {
    assert(binding >= VE::Bindings::TextureDiffuseBinding && binding < BindingCount && !image.IsEmpty());
    _bindings[binding] = {.Image = image.GetHandle(),
                          .View = image.GetView(),
                          .Sampler = sampler,
                          .Aspect = image.GetAspect(),
                          .Layout = ReadLayoutOf(image.IsDepth()),
                          .Levels = image.GetMipLevels()};
    for (auto& dirty : _dirtyBindings) {
        dirty |= 1u << binding;
    }
}

void GpuCommands::BindVertexBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset) {
    assert(binding < _vertexBuffers.size());
    _vertexBuffers[binding] = {.Buffer = buffer.HasStorage() ? buffer.GetHandle() : _dummyBuffer, .Offset = offset};
    _areVertexBuffersPushed = false;
}

void GpuCommands::BindIndexBuffer(const GpuBuffer& buffer) {
    _indexBuffer = buffer.HasStorage() ? buffer.GetHandle() : _dummyBuffer;
    _isIndexBufferPushed = false;
}

#pragma endregion

#pragma region Pipelines and dispatches

void GpuCommands::Use(const GpuPipeline& pipeline) {
    _pipelines[BindPointIndex(pipeline.GetBindPoint())] = pipeline.GetHandle();
}

void GpuCommands::Dispatch(const uint32_t groupCountX, const uint32_t groupCountY, const uint32_t groupCountZ) {
    assert(_pipelines[BindPointIndex(VK_PIPELINE_BIND_POINT_COMPUTE)] != VK_NULL_HANDLE);
    if (groupCountX == 0 || groupCountY == 0 || groupCountZ == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    // A dispatch is not made inside the scope of a render target.
    _endRendering();
    // A dispatch may read and write any buffer: it follows what was written, and what is written after it follows it.
    _beforeAccess(true);
    _prepareToRun(VK_PIPELINE_BIND_POINT_COMPUTE);
    vkCmdDispatch(commandBuffer, groupCountX, groupCountY, groupCountZ);
    _hasPendingWrites = true;
}

#pragma endregion

#pragma region Drawing

void GpuCommands::SetRenderTarget(const std::span<const GpuImage* const> colors, const GpuImage* const depth) {
    assert(colors.size() <= _target.Colors.size());
    _endRendering();
    const auto describe{[](const GpuImage& image) {
        return TargetImage{.Image = image.GetHandle(),
                           .View = image.GetView(),
                           .Aspect = image.GetAspect(),
                           .Width = image.GetWidth(),
                           .Height = image.GetHeight(),
                           .IsSampled = image.IsSampled()};
    }};
    _target = {};
    for (const GpuImage* const color : colors) {
        _target.Colors[_target.ColorCount++] = describe(*color);
    }
    if (depth != nullptr) {
        _target.Depth = describe(*depth);
        _target.HasDepth = true;
    }
    _viewport.reset();
    _isViewportPushed = false;
}

void GpuCommands::SetViewport(const int32_t x, const int32_t y, const uint32_t width, const uint32_t height) {
    _viewport = VkRect2D{.offset = {x, y}, .extent = {width, height}};
    _isViewportPushed = false;
}

void GpuCommands::ClearRenderTarget(const GpuClear& clear) {
    static_cast<void>(GetCommandBuffer());
    _endRendering();
    _beginRendering(&clear);
    _endRendering();
}

void GpuCommands::SetCullBackFaces(const bool cull) {
    _cullsBackFaces = cull;
    _isCullPushed = false;
}

void GpuCommands::Draw(const uint32_t vertexCount, const uint32_t instanceCount, const uint32_t firstVertex, const uint32_t firstInstance) {
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _prepareToDraw();
    vkCmdDraw(commandBuffer, vertexCount, instanceCount, firstVertex, firstInstance);
}

void GpuCommands::DrawIndexedIndirect(const GpuBuffer& commands, const std::size_t offset, const uint32_t drawCount) {
    assert(commands.HasStorage());
    if (drawCount == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _prepareToDraw();
    vkCmdDrawIndexedIndirect(commandBuffer, commands.GetHandle(), offset, drawCount, 20);
}

void GpuCommands::EndRendering() {
    _endRendering();
}

VkCommandBuffer GpuCommands::BeginRenderingForOthers() {
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    if (!_isRendering) {
        _beginRendering(nullptr);
    }
    // What the others bind and set is not ours: the next draw gives everything again.
    _boundPipelines.fill(VK_NULL_HANDLE);
    _arePushConstantsPushed = false;
    _dirtyBindings.fill((1u << BindingCount) - 1);
    _isViewportPushed = false;
    _isCullPushed = false;
    _areVertexBuffersPushed = false;
    _isIndexBufferPushed = false;
    return commandBuffer;
}

#pragma endregion

#pragma region For the device and the objects of the GPU

VkCommandBuffer GpuCommands::GetCommandBuffer() {
    if (_commandBuffer == VK_NULL_HANDLE) {
        _commandBuffer = _device._acquireCommandBuffer();
        const VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        Check(vkBeginCommandBuffer(_commandBuffer, &beginInfo), "vkBeginCommandBuffer");
        // What a command buffer finds: no pipeline, no push constants, no descriptors, no state. They are given when they are needed.
        _boundPipelines.fill(VK_NULL_HANDLE);
        _arePushConstantsPushed = false;
        _dirtyBindings.fill((1u << BindingCount) - 1);
        _areVertexBuffersPushed = false;
        _isIndexBufferPushed = false;
        _isViewportPushed = false;
        _isCullPushed = false;
        _isRendering = false;
        // What read and wrote buffers stays pending: the GPU may still be doing the command buffer before, which was not waited for.
        if (!_areDummiesInitialized) {
            _initializeDummies();
        }
    }
    return _commandBuffer;
}

VkCommandBuffer GpuCommands::End() {
    if (_commandBuffer != VK_NULL_HANDLE) {
        _endRendering();
    }
    const VkCommandBuffer commandBuffer{_commandBuffer};
    if (commandBuffer != VK_NULL_HANDLE) {
        Check(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
        _commandBuffer = VK_NULL_HANDLE;
    }
    return commandBuffer;
}

void GpuCommands::OnSubmitted(const uint64_t serial) {
    for (const auto chunk : _usedChunks) {
        _chunks[chunk].Serial = serial;
    }
    _usedChunks.clear();
}

void GpuCommands::ReplaceBuffer(const VkBuffer oldBuffer, const VkBuffer newBuffer) {
    // A buffer that had no storage was bound to nothing.
    if (oldBuffer == VK_NULL_HANDLE) {
        return;
    }
    const VkBuffer replacement{newBuffer != VK_NULL_HANDLE ? newBuffer : _dummyBuffer};
    for (uint32_t binding{0}; binding < VE::Bindings::TextureDiffuseBinding; ++binding) {
        if (_bindings[binding].Buffer == oldBuffer) {
            _bindings[binding].Buffer = replacement;
            for (auto& dirty : _dirtyBindings) {
                dirty |= 1u << binding;
            }
        }
    }
    for (auto& vertexBuffer : _vertexBuffers) {
        if (vertexBuffer.Buffer == oldBuffer) {
            vertexBuffer.Buffer = replacement;
            _areVertexBuffersPushed = false;
        }
    }
    if (_indexBuffer == oldBuffer) {
        _indexBuffer = replacement;
        _isIndexBufferPushed = false;
    }
}

void GpuCommands::ForgetImage(const VkImage image, const VkImageView view) {
    // An image that is drawn on is not any more: its last commands are recorded first.
    const bool isInTarget{std::ranges::any_of(std::span{_target.Colors}.first(_target.ColorCount), [image](const TargetImage& target) { return target.Image == image; }) ||
                          (_target.HasDepth && _target.Depth.Image == image)};
    if (isInTarget) {
        _endRendering();
        _target = {};
    }
    for (uint32_t binding{VE::Bindings::TextureDiffuseBinding}; binding < BindingCount; ++binding) {
        if (_bindings[binding].Image == image || _bindings[binding].View == view) {
            const bool isShadowMap{binding == VE::Bindings::ShadowMapBinding};
            _bindings[binding] = {.Image = isShadowMap ? _dummyDepth : _dummyColor,
                                  .View = isShadowMap ? _dummyDepthView : _dummyColorView,
                                  .Sampler = isShadowMap ? _dummyDepthSampler : _dummyColorSampler,
                                  .Aspect = isShadowMap ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT,
                                  .Layout = ReadLayoutOf(isShadowMap)};
            for (auto& dirty : _dirtyBindings) {
                dirty |= 1u << binding;
            }
        }
    }
    _layouts.erase(image);
}

VkImageLayout GpuCommands::GetLayout(const VkImage image) const {
    const auto found{_layouts.find(image)};
    return found != _layouts.end() ? found->second : VK_IMAGE_LAYOUT_UNDEFINED;
}

#pragma endregion

void GpuCommands::_bindBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    _bindings[binding] = {
        .Buffer = buffer.HasStorage() ? buffer.GetHandle() : _dummyBuffer,
        .Offset = offset,
        .Range = bytes == WholeBuffer ? VK_WHOLE_SIZE : bytes,
    };
    for (auto& dirty : _dirtyBindings) {
        dirty |= 1u << binding;
    }
}

void GpuCommands::_beforeAccess(const bool writes) {
    if (!_hasPendingWrites && !(writes && _hasPendingReads)) {
        return;
    }
    VkPipelineStageFlags2 sourceStages{0};
    VkAccessFlags2 sourceAccesses{0};
    if (_hasPendingWrites) {
        sourceStages |= VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        sourceAccesses |= BufferWrites;
    }
    if (_hasPendingReads) {
        // What read it, which a write must not overtake: shaders, the draws, and the copies that take its bytes.
        sourceStages |= VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        sourceAccesses |= BufferReads & ~VK_ACCESS_2_TRANSFER_READ_BIT;
    }
    const VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = sourceStages,
        .srcAccessMask = sourceAccesses,
        .dstStageMask = BufferStages,
        .dstAccessMask = BufferReads | BufferWrites,
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(_commandBuffer, &dependency);
    _hasPendingWrites = false;
    _hasPendingReads = false;
}

void GpuCommands::_prepareToRun(const VkPipelineBindPoint bindPoint) {
    const std::size_t index{BindPointIndex(bindPoint)};
    if (_boundPipelines[index] != _pipelines[index]) {
        vkCmdBindPipeline(_commandBuffer, bindPoint, _pipelines[index]);
        _boundPipelines[index] = _pipelines[index];
    }
    if (!_arePushConstantsPushed && _pushConstantBytes > 0) {
        vkCmdPushConstants(_commandBuffer, _device.GetPipelineLayout(), AllShaderStages, 0, static_cast<uint32_t>(_pushConstantBytes), _pushConstants.data());
        _arePushConstantsPushed = true;
    }
    _pushDescriptors(bindPoint);
}

void GpuCommands::_pushDescriptors(const VkPipelineBindPoint bindPoint) {
    uint32_t& dirty{_dirtyBindings[BindPointIndex(bindPoint)]};
    if (dirty == 0) {
        return;
    }
    std::array<VkDescriptorBufferInfo, BindingCount> bufferInfos{};
    std::array<VkDescriptorImageInfo, BindingCount> imageInfos{};
    std::array<VkWriteDescriptorSet, BindingCount> writes{};
    uint32_t count{0};
    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        if ((dirty & (1u << binding)) == 0) {
            continue;
        }
        const Binding& bound{_bindings[binding]};
        VkWriteDescriptorSet& write{writes[count]};
        write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = binding, .descriptorCount = 1, .descriptorType = TypeOfBinding(binding)};
        if (binding >= VE::Bindings::TextureDiffuseBinding) {
            imageInfos[count] = {.sampler = bound.Sampler, .imageView = bound.View, .imageLayout = bound.Layout};
            write.pImageInfo = &imageInfos[count];
        } else {
            bufferInfos[count] = {.buffer = bound.Buffer, .offset = bound.Offset, .range = bound.Range};
            write.pBufferInfo = &bufferInfos[count];
        }
        ++count;
    }
    _device.GetPushDescriptorFunction()(_commandBuffer, bindPoint, _device.GetPipelineLayout(), 0, count, writes.data());
    dirty = 0;
}

void GpuCommands::_prepareToDraw() {
    assert((_target.ColorCount > 0 || _target.HasDepth) && _pipelines[BindPointIndex(VK_PIPELINE_BIND_POINT_GRAPHICS)] != VK_NULL_HANDLE);

    // What the shaders sample is in the layout for it, which is not changed inside the scope of a render target.
    for (uint32_t binding{VE::Bindings::TextureDiffuseBinding}; binding < BindingCount; ++binding) {
        const Binding& bound{_bindings[binding]};
        if (GetLayout(bound.Image) != bound.Layout) {
            _endRendering();
            _transitionImage(bound.Image, bound.Aspect, bound.Levels, bound.Layout);
        }
    }
    // The same for the buffers: a draw reads what was written before it, and the barrier is outside of the scope too.
    if (_hasPendingWrites) {
        _endRendering();
        _beforeAccess(false);
    }
    if (!_isRendering) {
        _beginRendering(nullptr);
    }

    _prepareToRun(VK_PIPELINE_BIND_POINT_GRAPHICS);

    const VkExtent2D targetSize{_target.ColorCount > 0 ? VkExtent2D{_target.Colors[0].Width, _target.Colors[0].Height}
                                                        : VkExtent2D{_target.Depth.Width, _target.Depth.Height}};
    if (!_isViewportPushed) {
        const VkRect2D area{_viewport.value_or(VkRect2D{.offset = {0, 0}, .extent = targetSize})};
        // A negative height flips y: clip space has y up as in OpenGL, which also has the origin of the viewport in the lower left corner.
        const VkViewport viewport{.x = static_cast<float>(area.offset.x),
                                  .y = static_cast<float>(static_cast<int32_t>(targetSize.height) - area.offset.y),
                                  .width = static_cast<float>(area.extent.width),
                                  .height = -static_cast<float>(area.extent.height),
                                  .minDepth = 0.f,
                                  .maxDepth = 1.f};
        const VkRect2D scissor{.offset = {area.offset.x, static_cast<int32_t>(targetSize.height) - area.offset.y - static_cast<int32_t>(area.extent.height)},
                               .extent = area.extent};
        vkCmdSetViewport(_commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(_commandBuffer, 0, 1, &scissor);
        _isViewportPushed = true;
    }
    if (!_isCullPushed) {
        vkCmdSetCullMode(_commandBuffer, _cullsBackFaces ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
        _isCullPushed = true;
    }
    if (!_areVertexBuffersPushed) {
        std::array<VkBuffer, 3> buffers{};
        std::array<VkDeviceSize, 3> offsets{};
        for (auto binding{0uz}; binding < buffers.size(); ++binding) {
            buffers[binding] = _vertexBuffers[binding].Buffer != VK_NULL_HANDLE ? _vertexBuffers[binding].Buffer : _dummyBuffer;
            offsets[binding] = _vertexBuffers[binding].Offset;
        }
        vkCmdBindVertexBuffers(_commandBuffer, 0, static_cast<uint32_t>(buffers.size()), buffers.data(), offsets.data());
        _areVertexBuffersPushed = true;
    }
    if (!_isIndexBufferPushed) {
        vkCmdBindIndexBuffer(_commandBuffer, _indexBuffer != VK_NULL_HANDLE ? _indexBuffer : _dummyBuffer, 0, VK_INDEX_TYPE_UINT32);
        _isIndexBufferPushed = true;
    }
    _hasPendingReads = true;
}

void GpuCommands::_beginRendering(const GpuClear* const clear) {
    assert(_target.ColorCount > 0 || _target.HasDepth);
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    for (const TargetImage& color : std::span{_target.Colors}.first(_target.ColorCount)) {
        _transitionImage(color.Image, color.Aspect, 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }
    if (_target.HasDepth) {
        _transitionImage(_target.Depth.Image, _target.Depth.Aspect, 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }

    std::array<VkRenderingAttachmentInfo, 4> colorInfos{};
    for (auto index{0uz}; index < _target.ColorCount; ++index) {
        const bool isCleared{clear != nullptr && clear->Color.has_value()};
        colorInfos[index] = {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = _target.Colors[index].View,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = isCleared ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = isCleared ? *clear->Color : VkClearColorValue{}},
        };
    }
    const bool isDepthCleared{clear != nullptr && clear->Depth.has_value()};
    const VkRenderingAttachmentInfo depthInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = _target.Depth.View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        .loadOp = isDepthCleared ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {.depth = isDepthCleared ? *clear->Depth : 1.f}},
    };
    const VkExtent2D size{_target.ColorCount > 0 ? VkExtent2D{_target.Colors[0].Width, _target.Colors[0].Height}
                                                  : VkExtent2D{_target.Depth.Width, _target.Depth.Height}};
    const VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {.offset = {0, 0}, .extent = size},
        .layerCount = 1,
        .colorAttachmentCount = _target.ColorCount,
        .pColorAttachments = colorInfos.data(),
        .pDepthAttachment = _target.HasDepth ? &depthInfo : nullptr,
    };
    vkCmdBeginRendering(commandBuffer, &renderingInfo);
    _isRendering = true;
}

void GpuCommands::_endRendering() {
    if (!_isRendering) {
        return;
    }
    vkCmdEndRendering(_commandBuffer);
    _isRendering = false;
    // What was drawn on can be read by the shaders: the next one that does needs no change of layout.
    for (const TargetImage& color : std::span{_target.Colors}.first(_target.ColorCount)) {
        if (color.IsSampled) {
            _transitionImage(color.Image, color.Aspect, 1, ReadLayoutOf(false));
        }
    }
    if (_target.HasDepth && _target.Depth.IsSampled) {
        _transitionImage(_target.Depth.Image, _target.Depth.Aspect, 1, ReadLayoutOf(true));
    }
}

void GpuCommands::_transition(const GpuImage& image, const VkImageLayout layout) {
    _transitionImage(image.GetHandle(), image.GetAspect(), image.GetMipLevels(), layout);
}

void GpuCommands::_transitionImage(const VkImage image, const VkImageAspectFlags aspect, const uint32_t levels, const VkImageLayout layout) {
    const VkImageLayout current{GetLayout(image)};
    if (current == layout) {
        return;
    }
    RecordImageBarrier(GetCommandBuffer(), image, aspect, 0, levels, current, layout);
    _layouts[image] = layout;
}

GpuCommands::StagingSpace GpuCommands::_allocateStaging(const std::size_t bytes) {
    constexpr std::size_t alignment{256};
    // The chunk in use, if the bytes fit.
    if (!_usedChunks.empty()) {
        StagingChunk& chunk{_chunks[_usedChunks.back()]};
        const std::size_t offset{AlignUp(chunk.Used, alignment)};
        if (offset + bytes <= chunk.Size) {
            chunk.Used = offset + bytes;
            return {chunk.Buffer, offset, chunk.Mapped + offset};
        }
    }

    // Another that the GPU is done with, large enough.
    const uint64_t completed{_device.GetCompletedSerial()};
    std::size_t index{_chunks.size()};
    for (auto candidate{0uz}; candidate < _chunks.size(); ++candidate) {
        const bool isInUse{std::ranges::contains(_usedChunks, candidate)};
        if (!isInUse && _chunks[candidate].Serial <= completed && _chunks[candidate].Size >= bytes) {
            index = candidate;
            break;
        }
    }
    if (index == _chunks.size()) {
        const std::size_t size{std::max(StagingChunkBytes, AlignUp(bytes, alignment))};
        const VkBufferCreateInfo bufferInfo{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = size,
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };
        const VmaAllocationCreateInfo allocationInfo{
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO,
        };
        StagingChunk chunk{.Size = size};
        VmaAllocationInfo allocation{};
        Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &chunk.Buffer, &chunk.Allocation, &allocation), "vmaCreateBuffer");
        chunk.Mapped = static_cast<std::byte*>(allocation.pMappedData);
        _chunks.push_back(chunk);
    }
    _chunks[index].Used = bytes;
    _chunks[index].Serial = 0;
    _usedChunks.push_back(index);
    return {_chunks[index].Buffer, 0, _chunks[index].Mapped};
}

void GpuCommands::_ensureReadback(const std::size_t bytes) {
    if (_readbackBytes >= bytes) {
        return;
    }
    // The one that was too small is not in use: the last read waited.
    if (_readbackBuffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(_device.GetAllocator(), _readbackBuffer, _readbackAllocation);
    }
    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = bytes,
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    // Memory that the CPU reads with no order: it is read back, so it is the kind that is cached.
    const VmaAllocationCreateInfo allocationInfo{
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO,
    };
    VmaAllocationInfo allocation{};
    Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &_readbackBuffer, &_readbackAllocation, &allocation), "vmaCreateBuffer");
    _readbackMapped = static_cast<std::byte*>(allocation.pMappedData);
    _readbackBytes = bytes;
}

void GpuCommands::_finishRead(const std::span<std::byte> bytes) {
    // What the copy wrote is there for the CPU when the GPU is done.
    const VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(_commandBuffer, &dependency);

    _device.FlushAndWait();
    Check(vmaInvalidateAllocation(_device.GetAllocator(), _readbackAllocation, 0, bytes.size()), "vmaInvalidateAllocation");
    std::memcpy(bytes.data(), _readbackMapped, bytes.size());
}

void GpuCommands::_sendPushConstants(const std::span<const std::byte> bytes) {
    assert(bytes.size() % 4 == 0 && bytes.size() <= VE::PushConstants::MaxBytes);
    std::ranges::copy(bytes, _pushConstants.begin());
    _pushConstantBytes = bytes.size();
    _arePushConstantsPushed = false;
}

void GpuCommands::_initializeDummies() {
    _areDummiesInitialized = true;
    vkCmdFillBuffer(_commandBuffer, _dummyBuffer, 0, VK_WHOLE_SIZE, 0);
    _hasPendingWrites = true;

    _transitionImage(_dummyColor, VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkClearColorValue white{.float32 = {1.f, 1.f, 1.f, 1.f}};
    const VkImageSubresourceRange colorRange{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};
    vkCmdClearColorImage(_commandBuffer, _dummyColor, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &white, 1, &colorRange);
    _transitionImage(_dummyColor, VK_IMAGE_ASPECT_COLOR_BIT, 1, ReadLayoutOf(false));

    _transitionImage(_dummyDepth, VK_IMAGE_ASPECT_DEPTH_BIT, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkClearDepthStencilValue farDepth{.depth = 1.f, .stencil = 0};
    const VkImageSubresourceRange depthRange{.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1};
    vkCmdClearDepthStencilImage(_commandBuffer, _dummyDepth, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &farDepth, 1, &depthRange);
    _transitionImage(_dummyDepth, VK_IMAGE_ASPECT_DEPTH_BIT, 1, ReadLayoutOf(true));
}
